/* AM32 app firmware, STM32C5 v0.16 bench bring-up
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
 * SAFETY / SCOPE OF v0.2:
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
 *
 * v0.2 (2026-12-26 bench: v0.1 LED bright shorter than
 * dark, no throttle response): that pattern matches the
 * bootloader v0.2 waiting blink (100 ms/s) as well as a
 * no-valid-frame app, so v0.2 opens with an unmistakable
 * 1.5 s solid startup marker -- if it never appears the
 * app was never entered (still in bootloader). Decode
 * fixes: accept bidirectional-DShot inverted CRC as well
 * as normal CRC (FC with bidir enabled inverts it, v0.1
 * rejected every such frame), sync capture to the
 * inter-frame idle gap instead of any rising edge
 * (mid-frame starts phase-locked onto the gap), and no
 * division inside the polling loops (elapsed_us divided
 * by 48 per poll, eating the DShot600/300 pulse budget).
 * LED state is blink-count encoded (see led_update).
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

#define GPIO_AFRH    (*(volatile uint32_t *)(GPIOA_BASE + 0x24UL))
/* NUCLEO-C562RE user button B1 = PC13 (active-low,
 * internal pull-up). C532EB UFQFPN24 does not bond
 * PC13: build product image with -DSTM32C532EB to
 * compile the button out entirely. */
#define GPIOC_BASE   0x42020800UL
#define GPIOC_MODER  (*(volatile uint32_t *)(GPIOC_BASE + 0x00UL))
#define GPIOC_PUPDR  (*(volatile uint32_t *)(GPIOC_BASE + 0x0CUL))
#define GPIOC_IDR    (*(volatile uint32_t *)(GPIOC_BASE + 0x10UL))
#define BTN_PIN 13UL
/* TIM2 input capture (RM0522 Table 3: TIM2 base
 * 0x40000000; Table 327 register offsets; RCC_APB1LENR
 * offset 0x09C bit 0 TIM2EN, RCC base 0x44020C00 from
 * AHB2ENR 0x44020C8C - 0x08C). Timers are clocked by
 * HCLK (RM0522 RCC note), so CNT ticks at 48 MHz,
 * same scale as DWT CYCCNT. */
#define RCC_APB1LENR (*(volatile uint32_t *)0x44020C9CUL)
#define TIM2_BASE    0x40000000UL
#define TIM2_CR1     (*(volatile uint32_t *)(TIM2_BASE + 0x00UL))
#define TIM2_SR      (*(volatile uint32_t *)(TIM2_BASE + 0x10UL))
#define TIM2_EGR     (*(volatile uint32_t *)(TIM2_BASE + 0x14UL))
#define TIM2_CCMR1   (*(volatile uint32_t *)(TIM2_BASE + 0x18UL))
#define TIM2_CCER    (*(volatile uint32_t *)(TIM2_BASE + 0x20UL))
#define TIM2_CNT     (*(volatile uint32_t *)(TIM2_BASE + 0x24UL))
#define TIM2_PSC     (*(volatile uint32_t *)(TIM2_BASE + 0x28UL))
#define TIM2_ARR     (*(volatile uint32_t *)(TIM2_BASE + 0x2CUL))
#define TIM2_CCR1    (*(volatile uint32_t *)(TIM2_BASE + 0x34UL))
#define TIM2_CCR2    (*(volatile uint32_t *)(TIM2_BASE + 0x38UL))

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

/* Version marker at app+0x1000 (0x08005000; moved from
 * +0x400/+0x800 as .text outgrew each), same idea as
 * APESCN FLASH_VERSION: configurator/tooling can find it
 * without running the app. */
__attribute__((section(".app_version"), used))
static const char app_version[] = "AM32_STM32C5_APP_V0.19";

/* File name at 0x0800DFE0 (32 B, 64K layout, official
 * AM32 position EEPROM-32, NUL-padded): configurator
 * parses the .hex for this record. v0.4/v0.5 had it yet
 * still failed: borrowed signature 0x1506 has
 * flash_offset 0 in the official configurator, so it
 * looks at hex address 0xDFE0, not 0x0800DFE0. The
 * Makefile therefore rebases app.hex to offset 0 for
 * the configurator (app-stlink.hex keeps 0x0800xxxx).
 * Name must match bootloader/main.c exactly. */
__attribute__((section(".file_name"), used))
static const char file_name[32] = "STM32C5";

/* ---- settings page: presence check only in v0.2 -------- */
static bool settings_present(void)
{
    const volatile uint8_t *p =
        (const volatile uint8_t *)(FLASH_BASE + EEPROM_OFFSET);
    for (int i = 0; i < 16; i++) {
        if (p[i] != 0xFFU) return true;
    }
    return false;
}

/* ---- Signal decode: DShot + PWM family -------------- */
/* v0.7 (2026-12-26 bench: bootloader v0.3 normal, app
 * decode failed, LED did not vary with the PWM value):
 * two candidate causes, both fixed here.
 * (1) The old LED only distinguished throttle 0 vs >0,
 *     so a changing value was invisible even when frames
 *     decoded. LED blink rate is now proportional to
 *     throttle permille (see led_update).
 * (2) If the FC/tester sends a PWM-family signal
 *     (standard PWM 1000-2000 us, OneShot125/42,
 *     Multishot) instead of DShot, the old decoder
 *     rejected every pulse. Capture now records one
 *     burst and auto-detects: 16 pulses = DShot
 *     (CRC-checked, normal + bidirectional inverted),
 *     1 pulse = PWM family by width. Which signal KKo's
 *     source sends is unconfirmed; this covers both.
 * Debugger-visible diagnostics: dbg_mode (0 none,
 * 1 DShot, 2 PWM, 3 OneShot125, 4 OneShot42,
 * 5 Multishot), dbg_pulse_us, dbg_throttle_permille,
 * dbg_frame_count, dbg_fail_count, dbg_last_edges. */
static volatile bool last_telemetry_req;
static volatile bool last_bidir_crc;
static uint32_t last_frame_cycles;
static uint32_t last_edge_cycles;
static bool     have_frame;
static bool     have_edge;
static volatile uint32_t dbg_mode;
static volatile uint32_t dbg_pulse_us;
static volatile uint32_t dbg_throttle_permille;
static volatile uint32_t dbg_frame_count;
static volatile uint32_t dbg_fail_count;
static volatile uint32_t dbg_last_edges;
static uint32_t signal_pwm_us;
static volatile uint32_t dbg_pwm_us;
static volatile uint32_t dbg_led_hz;

static uint16_t clamp_permille(int32_t v)
{
    if (v < 0) return 0U;
    if (v > 1000) return 1000U;
    return (uint16_t)v;
}
static bool decode_success(uint32_t mode, uint16_t permille, uint32_t pwm_us)
{
    dbg_mode = mode;
    signal_pwm_us = pwm_us;
    dbg_pwm_us = pwm_us;
    dbg_throttle_permille = permille;
    dbg_frame_count++;
    last_frame_cycles = now_cycles();
    have_frame = true;
    return true;
}

/* v0.9 (2026-12-26 bench: v0.8 still only caught the
 * initial frame; Betaflight DShot300 confirmed by KKo):
 * DShot300 bit = 3.33 us, bit-1 low gap only 0.83 us
 * (40 cycles at 48 MHz). v0.8's poll loop paid a
 * function call plus a CYCCNT read every iteration to
 * check the 1 ms LED timer, so it could miss that low
 * gap, merge two bits and shift cap_n parity; its
 * resync then depended on a >25 us idle-low discard,
 * which never fires if the inter-frame gap is shorter,
 * phase-locking every later frame at the wrong offset
 * -- exactly "initial frame only".
 * v0.9 replaces the state machine with burst capture:
 * (1) arm on idle-low >= 6 us (DShot300 longest
 *     intra-frame low is bit-0, 2.08 us; 150: 4.17 us,
 *     so 6 us only occurs between frames), with a
 *     1 ms timeout so LED/no-signal state still runs;
 *     if edges were seen but no 6 us gap ever came,
 *     capture unarmed anyway -- (3) handles it.
 * (2) tight capture loop: one IDR read + compare per
 *     iteration, CYCCNT read only on an edge (and every
 *     16 spins for the idle check), up to 64 edges,
 *     burst ends on idle-low > 6 us. Nothing else runs
 *     during the 53 us frame, so no 40-cycle gap is
 *     missed to LED bookkeeping.
 * (3) alignment search: try every start offset in the
 *     captured burst, latest 32 edges first, CRC (normal
 *     + bidirectional inverted) decides. A burst that
 *     started mid-frame or merged a bit still yields
 *     the aligned frame; resync no longer depends on
 *     gap length at all.
 * (4) frame-count LED diagnostic: every 8192nd valid
 *     frame forces the LED off for 50 ms (blip). At a
 *     ~8 kHz DShot frame rate that is ~1 blip/s; the
 *     interval scales with frame rate. Blips continuing
 *     = frames still decoding; blips stopped with the
 *     pattern frozen = decode really has stalled.
 *     dbg_frame_count/dbg_fail_count/dbg_burst_edges/
 *     dbg_align_start are debugger-visible. */
static uint32_t cap_edges[64];
static uint8_t cap_rising[64]; /* AM32-style: keep edge polarity */
static volatile uint32_t dbg_burst_edges;
static volatile uint32_t dbg_align_start;
static volatile uint32_t dbg_idle_high;
static volatile uint32_t dbg_inverted;
static void decode_pwm_pulse(uint32_t rise, uint32_t fall)
{
    uint32_t us = (fall - rise) / CYCLES_PER_US;
    dbg_pulse_us = us;
    dbg_last_edges = 2UL;
    if (us >= 800UL && us <= 2200UL)
        decode_success(2UL, clamp_permille((int32_t)us - 1000), us);
    else if (us >= 100UL && us <= 280UL)
        decode_success(3UL, clamp_permille(((int32_t)us - 125) * 8),
                       1000UL + (uint32_t)clamp_permille(((int32_t)us - 125) * 8));
    else if (us >= 35UL && us <= 95UL)
        decode_success(4UL, clamp_permille(
            ((int32_t)us - 42) * 1000 / 42),
            1000UL + (uint32_t)clamp_permille(
            ((int32_t)us - 42) * 1000 / 42));
    else if (us >= 4UL && us <= 30UL)
        decode_success(5UL, clamp_permille(
            ((int32_t)us - 5) * 1000 / 20),
            1000UL + (uint32_t)clamp_permille(
            ((int32_t)us - 5) * 1000 / 20));
    else
        dbg_fail_count++;
}

/* Try to decode 32 edges starting at cap_edges[start]
 * as one DShot frame. No division except on success. */
/* v0.14 AM32-main-style decode: AM32 does not burst-
 * guess polarity; its timer/DMA input capture records
 * timestamped edges of known polarity, measures the
 * ACTIVE pulse width of each bit, classifies against
 * the bit period (bit-1 active = 75%, bit-0 = 37.5%),
 * assembles 16 bits and CRC-checks (inverted CRC =
 * bidirectional telemetry request line). Mirrored
 * here: cap_rising[] preserves polarity from TIM2
 * CCR1(rising)/CCR2(falling) or GPIO level; a frame
 * must strictly alternate edges; on an inverted
 * (idle-high) line the active pulse is the LOW
 * segment, so bit-1 is the SHORTER segment. */
static bool decode_dshot_at(int start)
{
    bool inverted = !cap_rising[start];
    for (int i = 0; i < 32; i++) {
        bool want_rising = inverted ? (i & 1) : !(i & 1);
        if ((bool)cap_rising[start + i] != want_rising)
            return false;
    }
    uint32_t total = cap_edges[start + 30] - cap_edges[start];
    if (total < 900UL || total > 6000UL)
        return false;
    uint16_t frame = 0;
    for (int i = 0; i < 16; i++) {
        uint32_t active = cap_edges[start + i * 2 + 1]
                        - cap_edges[start + i * 2];
        /* sanity: active 15%..85% of one bit period
         * (period = total/15) */
        if (active * 1500UL < total * 15UL ||
            active * 1500UL > total * 85UL)
            return false;
        frame = (uint16_t)(frame << 1);
        /* normal: bit-1 active 75% > 56% threshold;
         * inverted: bit-1 active (low) 25% < 44% */
        bool bit1 = inverted
            ? (active * 1500UL < total * 44UL)
            : (active * 1500UL > total * 56UL);
        if (bit1)
            frame |= 1U;
    }
    uint16_t value = (uint16_t)(frame >> 4);
    uint16_t crc = (uint16_t)(frame & 0xFU);
    uint16_t calc = (uint16_t)(
        (value ^ (value >> 4) ^ (value >> 8)) & 0xFU);
    if (crc == calc) last_bidir_crc = false;
    else if (crc == (uint16_t)(~calc & 0xFU))
        last_bidir_crc = true;
    else return false;
    dbg_inverted = inverted ? 1UL : 0UL;
    uint16_t throttle = (uint16_t)(value >> 1);
    last_telemetry_req = (value & 1U) != 0U;
    uint16_t permille = throttle <= 47U ? 0U :
        clamp_permille((int32_t)(throttle - 48U) * 1000 / 1999);
    dbg_align_start = (uint32_t)start;
    dbg_last_edges = 32UL;
    return decode_success(1UL, permille, 1000UL + permille);
}

static void decode_burst(int n)
{
    dbg_burst_edges = (uint32_t)n;
    if (n == 2 && cap_rising[0] && !cap_rising[1]) {
        decode_pwm_pulse(cap_edges[0], cap_edges[1]);
        return;
    }
    if (n >= 32) {
        /* Latest complete frame first, then walk back
         * one edge at a time; CRC picks the alignment. */
        for (int start = n - 32; start >= 0; start--) {
            if (decode_dshot_at(start))
                return;
        }
    }
    dbg_fail_count++;
}

/* Capture one burst. Returns edge count, 0 if no
 * signal within 1 ms (caller updates LED).
 * v0.10 (2026-12-26 bench: v0.9 throttle adjust no
 * reaction, disconnecting FC gave obvious blink
 * change): v0.9 armed only on idle-LOW >= 6 us and
 * ended a burst only on idle-low. If Betaflight has
 * bidirectional DShot enabled the line is inverted
 * (idle-HIGH, low pulses): arm never fires, capture
 * starts on the 1 ms timeout mid-stream and ends on
 * the 64-edge cap / 3 ms guard, so no burst is ever
 * frame-aligned and CRC rejects everything -- LED
 * sits in decode-fail (3 blinks) whatever the
 * throttle, and only disconnect (edges stop, pull-
 * down) changes the pattern to 1 blink. That matches
 * the bench report exactly. Whether bidir is enabled
 * on KKo's FC is unconfirmed, so v0.10 is polarity-
 * agnostic instead of assuming: arm/end on EITHER
 * level stable >= 6 us (intra-frame longest stable
 * run is 2.5 us at DShot300, 5 us at DShot150 bit-1
 * high/low pulse, so 6 us stable only occurs between
 * frames or with no signal). Pulse width between
 * edge pairs is the same formula for idle-low (high
 * pulses) and idle-high (low pulses), so decode is
 * unchanged. dbg_idle_high records the armed level:
 * 1 = inverted/bidir line, 0 = normal idle-low. */
static int capture_burst_gpio(void)
{
    const uint32_t mask = 1UL << SIG_PIN;
    const uint32_t idle_cycles = 6UL * CYCLES_PER_US;
    uint32_t t0 = DWT_CYCCNT;
    uint32_t last_edge = t0;
    bool saw_edge = false;
    uint32_t prev = GPIO_IDR & mask;

    /* Arm: wait for either level stable >= 6 us. */
    for (;;) {
        uint32_t cur = GPIO_IDR & mask;
        uint32_t now = DWT_CYCCNT;
        if (cur != prev) {
            prev = cur;
            saw_edge = true;
            last_edge = now;
            last_edge_cycles = now;
            have_edge = true;
        }
        if (now - last_edge >= idle_cycles)
            break;                  /* armed */
        if (now - t0 >= 1000UL * CYCLES_PER_US) {
            if (!saw_edge)
                return 0;           /* no signal */
            break;                  /* unarmed capture */
        }
    }
    dbg_idle_high = prev ? 1UL : 0UL;

    /* Tight capture: IDR read + compare only; CYCCNT
     * on edges and every 16 spins for idle/timeout. */
    int n = 0;
    uint32_t spin = 0;
    uint32_t cap_t0 = DWT_CYCCNT;
    last_edge = cap_t0;
    prev = GPIO_IDR & mask;
    for (;;) {
        uint32_t cur = GPIO_IDR & mask;
        if (cur != prev) {
            prev = cur;
            uint32_t now = DWT_CYCCNT;
            last_edge = now;
            last_edge_cycles = now;
            have_edge = true;
            if (n < 64) {
                cap_rising[n] = cur ? 1U : 0U;
                cap_edges[n++] = now;
            }
            if (n >= 64)
                break;
        } else if ((++spin & 0xFUL) == 0UL) {
            uint32_t now = DWT_CYCCNT;
            if (n > 0 && now - last_edge > idle_cycles)
                break;              /* burst complete */
            if (now - cap_t0 > 3000UL * CYCLES_PER_US)
                break;              /* stuck/no-signal guard */
        }
    }
    return n;
}


/* v0.11 (2026-12-26 bench: bootloader v0.11 write OK,
 * app DShot300 throttle increase, LED unchanged):
 * GPIO polling reads IDR over the AHB bridge; that
 * read latency/jitter is comparable to the DShot300
 * bit-1 low gap (0.83 us), so edges merge, CRC
 * rejects, and the LED never sees a new value. Move
 * edge timestamping into hardware: TIM2_CH1 (PA15
 * AF1) input capture, with BOTH capture channels
 * mapped on TI1 -- CCR1 on rising edges (CC1S=01,
 * CC1P=0), CCR2 on falling edges (CC2S=10 maps IC2
 * on tim_ti1, CC2P=1). Each channel then holds its
 * timestamp for a full bit period (3.33 us at
 * DShot300) instead of the 0.83 us opposite-edge
 * gap, so the CPU poll of TIM2_SR cannot overrun
 * a capture. Edges are collected per burst and
 * sorted by timestamp before the existing CRC
 * alignment search; polarity-agnostic decode is
 * unchanged (idle-low and idle-high both work).
 * If TIM2 capture produces no edges at all for
 * 1 s (AF/register assumption wrong on this
 * silicon), main falls back to the v0.10 GPIO
 * polling burst, whose IDR read still works with
 * PA15 in AF mode -- no worse than v0.10.
 * dbg_tim_edges counts TIM2-captured edges so a
 * debugger can prove which path is live. */
static volatile uint32_t dbg_tim_edges;
static void tim2_capture_init(void)
{
    RCC_APB1LENR |= (1UL << 0);         /* TIM2EN */
    (void)RCC_APB1LENR;
    TIM2_CR1 = 0UL;                     /* CEN off */
    TIM2_PSC = 0UL;                     /* 48 MHz tick */
    TIM2_ARR = 0xFFFFFFFFUL;
    TIM2_CCMR1 = (1UL << 0)             /* CC1S=01: IC1 on TI1 */
               | (2UL << 8);            /* CC2S=10: IC2 on TI1 */
    /* CC1E rising (CC1P=0, CC1NP=0);
     * CC2E falling (CC2P=1, CC2NP=0) */
    TIM2_CCER = (1UL << 0) | (1UL << 4) | (1UL << 5);
    TIM2_EGR = 1UL;                     /* UG: load PSC/ARR */
    TIM2_SR = 0UL;
    TIM2_CR1 = 1UL;                     /* CEN */
}
/* Capture one burst via TIM2. Returns edge count,
 * 0 if no capture within 1 ms (caller updates LED
 * and may fall back to GPIO polling). */
static int capture_burst_tim(void)
{
    int n = 0;
    uint32_t t0 = DWT_CYCCNT;
    uint32_t last_cap = t0;
    for (;;) {
        uint32_t sr = TIM2_SR;
        if (sr & 0x6UL) {               /* CC1IF|CC2IF */
            if (sr & 0x2UL) {
                uint32_t ts = TIM2_CCR1; /* read clears CC1IF */
                if (n < 64) { cap_rising[n]=1U; cap_edges[n++]=ts; }
                dbg_tim_edges++;
            }
            if (sr & 0x4UL) {
                uint32_t ts = TIM2_CCR2;
                if (n < 64) { cap_rising[n]=0U; cap_edges[n++]=ts; }
                dbg_tim_edges++;
            }
            last_cap = DWT_CYCCNT;
            last_edge_cycles = last_cap;
            have_edge = true;
            if (n >= 64)
                break;
            continue;
        }
        uint32_t now = DWT_CYCCNT;
        if (n > 0 && now - last_cap > 6UL * CYCLES_PER_US)
            break;                      /* burst complete */
        if (n == 0 && now - t0 > 1000UL * CYCLES_PER_US)
            return 0;                   /* no signal */
        if (now - t0 > 3000UL * CYCLES_PER_US)
            break;                      /* guard */
    }
    /* CCR1/CCR2 reads can append a pair out of order;
     * sort by timestamp (insertion sort, n <= 64,
     * runs between frames, not inside the burst). */
    for (int i = 1; i < n; i++) {
        uint32_t v = cap_edges[i];
        uint8_t r = cap_rising[i];
        int j = i - 1;
        while (j >= 0 && (int32_t)(cap_edges[j] - v) > 0) {
            cap_edges[j + 1] = cap_edges[j];
            cap_rising[j + 1] = cap_rising[j];
            j--;
        }
        cap_edges[j + 1] = v;
        cap_rising[j + 1] = r;
    }
    dbg_idle_high = (GPIO_IDR & (1UL << SIG_PIN)) ? 1UL : 0UL;
    return n;
}

/* ---- LED state reporting (blink-count encoded) -------- */
/* Startup: 1.5 s solid, 0.5 s dark, once -- app-entered
 * marker, distinct from every bootloader pattern. If it
 * never appears, the app was never entered.
 * Then, per 2 s group (100 ms blinks, 200 ms apart):
 *   1 blink : no signal edges at all on PA15
 *   3 blinks: edges seen but no CRC-valid frame
 *             (wrong rate / inverted line / not DShot)
 *   solid   : valid DShot, throttle 0
 *   100/100 : valid DShot, throttle > 0
 *   100/100 and unchanged with signal removed: fault
 * Settings page blank: three 150 ms blinks after the
 * startup marker, before the state pattern. */
static bool blink_group(uint32_t ms, uint32_t count)
{
    uint32_t t = ms % 2000UL;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t start = i * 300UL;
        if (t >= start && t < start + 100UL) return true;
    }
    return false;
}
static void led_update(void)
{
    bool fresh_frame = have_frame &&
        elapsed_us(last_frame_cycles) < 500000UL;
    bool fresh_edge = have_edge &&
        elapsed_us(last_edge_cycles) < 500000UL;
    /* Accumulated ms, not elapsed_us(0)/1000: CYCCNT
     * wraps every ~89.5 s, after which the absolute
     * ms jumped back to 0, ms-last_toggle_ms
     * underflowed, and the LED toggled every update
     * (dim/frozen, throttle change invisible). */
    static uint32_t ms_accum;
    static uint32_t last_ms_cycles;
    static bool ms_started;
    uint32_t now_c = now_cycles();
    if (!ms_started) {
        ms_started = true;
        last_ms_cycles = now_c;
    }
    /* Advance by whole ms only, keeping the sub-ms
     * remainder: v0.11 reset last_ms_cycles to now,
     * discarding up to ~1 ms per update, so ms ran
     * slow and the blink period stretched. */
    uint32_t delta_ms = (now_c - last_ms_cycles)
                      / (1000UL * CYCLES_PER_US);
    ms_accum += delta_ms;
    last_ms_cycles += delta_ms * 1000UL * CYCLES_PER_US;
    uint32_t ms = ms_accum;
    if (fresh_frame) {
        /* v0.15 (KKo 2026-12-26): LED blink frequency
         * follows the PWM value directly --
         *   <=1000: 1 Hz    1100: 2 Hz    1300: 3 Hz
         *   1500: 4 Hz      1700: 5 Hz    1900: 6 Hz
         *   2100: 7 Hz
         * Bands: <1100 = 1 Hz, then +1 Hz per +200
         * from 1100, capped 7 Hz at >=2100. DShot maps
         * throttle to PWM-equivalent 1000..2000
         * (1000+permille); standard PWM uses its real
         * pulse width, so 2100 is reachable there.
         * 50% duty square wave, half period 500/hz ms. */
        /* v0.18 (KKo 2026-12-26): solid band widened
         * to PWM <= 1100 (v0.17 was <=1000 solid,
         * 1001..1099 1 Hz). Above 1100 the v0.15
         * anchors are kept: 1101..1299 = 2 Hz,
         * 1300 = 3 Hz, +1 Hz per +200, cap 7 Hz at
         * >=2100; the 1 Hz band is gone.
         * dbg_led_hz = 0 marks solid. */
        if (signal_pwm_us <= 1100UL) {
            dbg_led_hz = 0UL;
            led_set(true);
        } else {
            uint32_t hz = 2UL + (signal_pwm_us - 1100UL) / 200UL;
            if (hz > 7UL) hz = 7UL;
            dbg_led_hz = hz;
            uint32_t half_ms = 500UL / hz;
            led_set((ms % (2UL * half_ms)) < half_ms);
        }
    } else if (fresh_edge) {
        /* v0.16: decode-fail was continuous 100/100
         * = 5 Hz, indistinguishable from PWM 1700's
         * 5 Hz success pattern. Three blinks per 2 s
         * group cannot be mistaken for any 1..7 Hz
         * throttle frequency. */
        led_set(blink_group(ms, 3UL));
    } else {
        led_set(blink_group(ms, 1UL)); /* no edges */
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

/* User button PC13: press = restart app (jump to app
 * reset handler with fresh stack; startup marker
 * replays). Not an MCU reset, so bootloader/session
 * state is untouched. Debounce 50 ms stable low. */
void reset_handler(void);
extern uint32_t _estack;
static void button_init(void)
{
#ifndef STM32C532EB
    RCC_AHB2ENR |= (1UL << 2);          /* GPIOC clock */
    (void)RCC_AHB2ENR;
    GPIOC_MODER &= ~(3UL << (BTN_PIN * 2UL));   /* input */
    GPIOC_PUPDR = (GPIOC_PUPDR & ~(3UL << (BTN_PIN * 2UL)))
                | (1UL << (BTN_PIN * 2UL));     /* pull-up */
#endif
}
static void button_poll(void)
{
#ifndef STM32C532EB
    static uint32_t low_since;
    static bool timing;
    static bool seen_high;
    bool low = (GPIOC_IDR & (1UL << BTN_PIN)) == 0UL;
    if (!low) { timing = false; seen_high = true; return; }
    /* v0.19: a PC13 that reads low from boot (wrong
     * polarity / floating / clock assumption) must
     * not restart the app every 50 ms forever --
     * that replays the startup marker as a continuous
     * fast blink and the throttle pattern never runs.
     * Only a high->low press counts. */
    if (!seen_high) return;
    if (!timing) { timing = true; low_since = now_cycles(); return; }
    if (elapsed_us(low_since) >= 50000UL) {
        led_set(false);
        __asm volatile ("msr msp, %0\n bx %1" ::
            "r"((uint32_t)&_estack), "r"((uint32_t)reset_handler));
        for (;;) { }
    }
#endif
}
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
    /* PA15 alternate function AF1 = TIM2_CH1 for
     * hardware input capture (v0.11); IDR remains
     * readable for the GPIO fallback / idle level. */
    GPIO_AFRH = (GPIO_AFRH & ~(0xFUL << 28)) | (1UL << 28);
    GPIO_MODER = (GPIO_MODER & ~(3UL << (SIG_PIN * 2UL)))
               | (2UL << (SIG_PIN * 2UL));
    GPIO_PUPDR = (GPIO_PUPDR & ~(3UL << (SIG_PIN * 2UL)))
               | (2UL << (SIG_PIN * 2UL));
    tim2_capture_init();
    button_init();

    /* App-entered marker: 1.5 s solid / 0.5 s dark.
     * Absent = still in bootloader (its waiting blink is
     * 100 ms per second, bright shorter than dark). */
    /* v0.3: repeat 3x. v0.2 single 1.5 s marker was
     * not seen on bench although throttle later
     * arrived, proving the app WAS entered -- the
     * single marker was simply missed during the
     * configurator jump. 3x 1 s on / 0.3 s off is
     * hard to miss and distinct from every
     * bootloader pattern. */
    /* v0.19 marker: 300 ms on / 200 ms off x6 (v0.18 x5).
     * v0.18 marker: 300 ms on / 200 ms off x5
     * (v0.17 was 300/200 x4; one more repeat proves
     * the new image). v0.16 marker: 200 ms on/off x4 -- slow enough
     * to see with the eye (v0.15 25 ms x15 read as a
     * dim flicker and could not prove app entry).
     * With bootloader v0.12 this plays right after
     * DShot is detected, no configurator CMD_RUN
     * needed. */
    for (int i = 0; i < 6; i++) {
        led_set(true);  delay_us(300000UL);
        led_set(false); delay_us(200000UL);
    }

    if (!settings_present()) {
        for (int i = 0; i < 3; i++) {
            led_set(true);  delay_us(150000UL);
            led_set(false); delay_us(150000UL);
        }
    }

    {
        uint32_t last_led = now_cycles();
        uint32_t burst_count = 0;
        for (;;) {
            button_poll();
            /* v0.13: if TIM2 captures edges but no
             * frame has decoded recently, take every
             * 32nd burst via GPIO polling instead, so
             * a TIM2-specific fault (AF, capture
             * mapping) cannot lock decode out forever.
             * IDR is readable with PA15 in AF mode. */
            bool stale = !have_frame ||
                elapsed_us(last_frame_cycles) > 500000UL;
            int n;
            if (stale && dbg_tim_edges > 0UL &&
                (burst_count++ & 31UL) == 31UL)
                n = capture_burst_gpio();
            else
                n = capture_burst_tim();
            if (n == 0 && dbg_tim_edges == 0UL) {
                /* TIM2 path never produced an edge:
                 * fall back to v0.10 GPIO polling so a
                 * wrong AF/register assumption cannot
                 * regress below v0.10 behaviour. Once
                 * TIM2 captures anything, stay on it. */
                n = capture_burst_gpio();
            }
            if (n > 0)
                decode_burst(n);
            /* LED between bursts (capture timeout is
             * 1 ms with no signal, one frame period
             * with signal); never inside capture. */
            if (now_cycles() - last_led >=
                1000UL * CYCLES_PER_US) {
                last_led = now_cycles();
                led_update();
            }
        }
    }
}
