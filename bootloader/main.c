/* AM32 bootloader, STM32C5 v0.11 identical-page-start fix
 * (register-direct, no HAL).
 *
 * Target: NUCLEO-C562RE (STM32C562RET6) now, STM32C532EB
 * (UFQFPN24) product later -- same image by design:
 *   - signal PA15 (AF11 USART1_TX / AF1 TIM2_CH1 on both;
 *     this version bitbangs it as GPIO, HDSEL/capture are
 *     app-stage options for bidirectional DShot)
 *   - LED PA5, PA4 forced analog (C532EB pin 8 multibond
 *     PA4/PA5; harmless on the EVB)
 *   - HSI only, reset SYSCLK = HSIDIV3 = 48 MHz
 *     (RM0522 section 9.4; verified on bench 2026-12-26:
 *     minimal-led image blinked ~1 Hz). No HSE/PLL/option
 *     bytes touched.
 *   - 64K-equivalent layout inside the first 64 KB:
 *     bootloader 0x08000000..0x08003FFF (16 KB),
 *     app        0x08004000..0x0800DFFF (~40 KB),
 *     file name  0x0800DFE0, EEPROM/settings 0x0800E000
 *     (8 KB page). All boundaries are 8 KB page aligned.
 *   - SRAM capped at 64 KB in the linker (C532EB limit).
 *
 * Protocol: AM32 4-way passthrough at 19200 8N1, idle high,
 * ported from the verified FRDM-MCXA174 build 85d503d5
 * with its nine fixes applied from the start:
 *   1. auto-baud clamp 49..55 us/bit from start-edge
 *      intervals of back-to-back bytes only
 *   2. calibration frozen during payload reception
 *   3. TX at the RX-calibrated rate, never fixed nominal
 *   4. ACK stop bit held driven exactly 1 bit time
 *   5. idempotent flash write + blank-page erase skip
 *      (FC PROG_FLASH ACK window is only ~40 ms)
 *   6. streaming BootInit signature scan, any offset,
 *      answered the moment the signature completes
 *   7. verify by direct memcmp after barriers (ICACHE is
 *      never enabled here; if a later version enables it,
 *      invalidate before verify -- LPCAC lesson)
 *   8. complete copy-over files, no patch
 *   9. minimal LED image proved the board first
 *      (2026-12-26, ~1 Hz)
 * Plus: absolute-time RX sampling and TX edges (no chained
 * delays), framing-failure resync inside a burst, no reply
 * to long non-BootInit bursts, address writes bounded to
 * the advertised 64K layout including payload tail.
 *
 * SEARCH-ONLY signature: FLASH_SIZE_CODE 0x15 is borrowed
 * from the known NXP 64K variant (configurator signature
 * 0x1506, same layout). Discovery verified on bench
 * 2026-12-26 (KKo: configurator search found the device).
 * It is NOT the final STM32C5 signature; configurator
 * support for C5 does not exist upstream yet. v0.2 is for
 * read verification first, then a sacrificial-board write
 * test only; do not flash a flight board until the
 * signature is decided.
 *
 * Deviations, deliberate for bench discrimination:
 *   - v0.12: DShot fast-edge stream before any session
 *     auto-jumps to a valid app (see
 *     dshot_autojump_check); passthrough stays here.
 *   - v0.4 (2026-12-26, app flash stuck at 1%):
 *     ERASE_FLASH now really erases the page at
 *     cur_address (blank page skipped), so page erase
 *     can happen outside the ~40 ms PROG ACK window;
 *     PROG page-start erase remains only as fallback.
 *     BAD triple-blink is non-blocking (was 480 ms of
 *     deaf RX eating FC retries), and every TX first
 *     waits for the line to sit idle-high 700 us so a
 *     late ACK cannot collide with an FC retry burst.
 *   - v0.5 (2026-12-26, v0.4 bench: read stuck at
 *     cmd_DeviceInitFlash, occasional crash on FC
 *     disconnect): the 700 us idle-drain is now ONLY
 *     before PROG/ERASE replies (the late-ACK case it
 *     was for). deviceInfo/READ/normal ACK reply at
 *     once, as in working v0.3 -- the drain delayed
 *     deviceInfo past the FC InitFlash reply window
 *     (hypothesis; session LED showed deviceInfo was
 *     sent, configurator never accepted it). Short
 *     commands before BootInit are now silent: DShot
 *     garbage decoded at 19200 no longer earns a BAD
 *     driven against the FC output, and a disconnect
 *     transient decoding as 00 00 00 00 can no longer
 *     CMD_RUN-jump into the app (looked like a crash).
 *     CMD_RUN also requires exactly 4 bytes. Vector
 *     table extended to the 16 core entries so a stray
 *     exception faults visibly instead of vectoring
 *     into .devinfo bytes.
 *   - v0.6 (2026-12-26, v0.5 bench: InitFlash fixed,
 *     write stuck at cmd_DeviceWrite): write path
 *     reverted to the proven v0.2/v0.3 form. The two
 *     v0.4 additions on that path are the suspects
 *     (hypothesis, not bench-proven): real ERASE_FLASH
 *     page erase (erase time vs FC ACK window unknown)
 *     and the 700 us idle-drain before PROG/ERASE ACK.
 *     ERASE_FLASH is a no-op ACK again; page erase
 *     happens inside save_flash at page start with
 *     blank-skip + identical-data fast ACK (fix 5),
 *     which already wrote successfully in v0.2.
 *     PROG/ERASE replies are immediate, no drain.
 *     v0.5 InitFlash/disconnect fixes retained.
 *   - v0.7 (2026-12-26, v0.6 bench: still stuck at
 *     cmd_DeviceWrite, LED fast-blinking): fast blink
 *     was ambiguous -- fault, read-OK and repeated BAD
 *     triple-blink all looked alike. Most likely it was
 *     repeated BAD: SET_BUFFER has no ACK, so the FC
 *     sends the payload immediately after it; if the
 *     gap is under the 5-bit burst-end threshold the
 *     two merge into one long burst, which decode()
 *     treated as garbage (silence + BAD blink) and the
 *     FC retry looped forever. Read worked because
 *     every read step waits for an ACK, so gaps exist.
 *     Fix: streaming command parser -- a known command
 *     decodes the moment its expected length arrives,
 *     no burst gap needed; payload may also arrive in
 *     pieces (partial payload kept across gaps, 200 ms
 *     expiry). LED patterns now fully separated (see
 *     LED section): fault 40/40 forever, BAD = slow
 *     blink count by reason, read OK = double blink.
 *     save_flash also accepts non-16-aligned offsets
 *     (merged into the surrounding 128-bit units)
 *     instead of rejecting them.
 *   - v0.8 (2026-12-26, v0.7 bench: still stuck at
 *     cmd_DeviceWrite 1%, LED faster than idle and
 *     faster again with FC removed): two suspects.
 *     (1) FLASH_ACR reset value 0x27 = LATENCY 7 WS +
 *     WRHIGHFREQ 2, the 136-144 MHz programming delay
 *     (RM0522 Table 20); at reset 48 MHz the correct
 *     setting is 1 WS + WRHIGHFREQ 0 (34-68 MHz row).
 *     Too-lax WRHIGHFREQ stretches every program/erase
 *     operation, so erase+256 B program can blow the
 *     ~40 ms FC ACK window on every retry. ACR is now
 *     set for 48 MHz at startup. ERASE_FLASH really
 *     erases again (blank-skip, no idle-drain -- the
 *     drain, not the erase, was the v0.4 InitFlash
 *     suspect) so page erase happens in the
 *     DevicePageErase step, outside the PROG window;
 *     an FC erase retry hits the blank page and ACKs
 *     at once. Flash sequence now follows RM0522
 *     6.3.5/6.3.6 exactly: wait BSY+DBNE+WBNE, clear
 *     error flags, unlock, clear all other op bits
 *     (PG/PER/BER/MER/FW) before setting one, verify
 *     blank after erase and each programmed unit.
 *     BAD blink count splits the write failure:
 *     4 = erase, 6 = program, 7 = verify.
 *     (2) LED faster than idle = BAD event retriggered
 *     by every FC retry (and by line noise with FC
 *     removed), restarting the blink each time so the
 *     count was unreadable. BAD events now latch:
 *     a new BAD does not restart an active event, so
 *     the first reason count plays out at fixed
 *     200/200 ms whatever the line does. led_set only
 *     writes BSRR on change and led_update is
 *     throttled to 1 ms, so RX wait loops no longer
 *     hammer GPIO/division between start edges.
 *   - v0.9 (2026-12-26, v0.8 bench: still stuck at
 *     cmd_DeviceWrite 1%, LED continuous fast blink):
 *     the v0.8 BAD latch had no inter-event pause, so
 *     FC retries retriggering BAD right after each
 *     count played out made 200/200 ms blink look
 *     continuous -- the reason count was still
 *     unreadable, and fault (40/40) could not be told
 *     from it by eye. BAD events now end with a
 *     1.2 s dark pause inside the latch, so the count
 *     is countable; fault is now mostly-on with a
 *     100 ms dark blip each second, unlike anything
 *     else. Two write-path suspects also fixed:
 *     (1) payload reception used the 5-bit burst-gap
 *     timeout while waiting for the first payload
 *     byte after SET_BUFFER (and between payload
 *     bytes); an FC pause longer than ~260 us there
 *     split the payload and phase-locked retries.
 *     Payload waits now allow 50 ms gaps.
 *     (2) CMD_RUN decoded from garbage could jump to
 *     the app mid-flash (LED then shows the app
 *     pattern, configurator stuck at DeviceWrite);
 *     CMD_RUN now jumps only after a successful
 *     PROG in this session, otherwise ACKs and stays.
 *   - v0.10 (2026-12-26, v0.9 bench: still stuck at
 *     cmd_DeviceWrite 1%, LED continuous four short
 *     blinks/sec = waiting pattern, no BAD count):
 *     the waiting pattern proves send_device_info()
 *     never ran this boot -- no session. Yet the
 *     configurator was already past InitFlash and
 *     retrying DeviceWrite, so board and host
 *     disagreed about session state (board reset /
 *     reflashed between connect and write, or a
 *     reset mid-flash; exact trigger unconfirmed).
 *     v0.5 silence for pre-BootInit short commands
 *     then made every write retry invisible: no ACK,
 *     no BAD, waiting LED forever. Fix: session
 *     recovery -- a CRC-valid known command is proof
 *     of a real FC (DShot garbage fails CRC), so it
 *     establishes the session and is answered, even
 *     without BootInit. CRC-invalid or unknown
 *     pre-session input stays silent (v0.5 lesson
 *     kept), and CMD_RUN still needs a session plus
 *     a successful PROG. Streaming decode also runs
 *     pre-session now, else SET_BUFFER+payload merged
 *     into one long burst and was discarded whole.
 *   - v0.11 (2026-12-26, v0.10 bench: still stuck at
 *     cmd_DeviceWrite 1%; video LED analysis: 100/100 ms
 *     x6 = app v0.10 boot marker, i.e. the old app was
 *     still in flash and the board had jumped to it after
 *     the failed write, so no BAD count was visible).
 *     Two write-path bugs fixed:
 *     (1) Identical-data fast ACK at a page-start chunk
 *     skipped the page erase. Configurator writeHex sends
 *     no DevicePageErase (official four_way.ts), so the
 *     bootloader must erase in PROG; if the first chunk
 *     of a page already matches flash (reflashing the
 *     same app), later differing chunks then program
 *     over old data and fail (ECC/program error) on
 *     every retry. Page-start chunks now erase+rewrite
 *     unless the page was already erased this session
 *     (mask), which keeps FC retry idempotent.
 *     Betaflight BL_WriteFlash ACK window is 500 ms
 *     (serial_4way_avrootloader.c), not ~40 ms, so
 *     erase+256 B fits.
 *     (2) Partial payload was kept for resume across a
 *     50 ms gap; an FC/configurator retry then had its
 *     SET_ADDRESS consumed as payload continuation
 *     (phase lock). Payload bytes now allow only a
 *     2 ms inter-byte gap (Betaflight sends the payload
 *     back-to-back; first byte gets 12 ms for its 4 ms
 *     no-ACK wait after SET_BUFFER), and an incomplete
 *     payload is discarded + BAD CRC, never resumed.
 *     Diagnostics: BAD blink count now repeats until
 *     the next ACK, and CMD_RUN does not jump to the
 *     app if any write failed this session, so the
 *     failure count stays readable on video instead of
 *     being replaced by the app boot marker.
 *
 * Register facts: GPIOA 0x42020000, RCC 0x44020C00,
 * RCC_AHB2ENR +0x08C bit0 GPIOAEN, GPIO MODER +0x00 /
 * BSRR +0x18 (RM0522, as in minimal-led). GPIO OTYPER
 * +0x04 / OSPEEDR +0x08 / PUPDR +0x0C / IDR +0x10 are the
 * standard STM32 GPIO offsets (not yet bench-verified on
 * C5). FLASH registers 0x40022000 (RM0522 Table 3);
 * ACR +0x000, KEYR +0x004, SR +0x020, CR +0x028,
 * CCR +0x030 (RM0522 section 6.10); unlock keys
 * 0x45670123 / 0xCDEF89AB; CR LOCK bit0, PG bit1,
 * PER bit2, STRT bit5, PNB bits 12:6, BKSEL bit31;
 * SR BSY bit0, WBNE bit1, DBNE bit3, error flags
 * bits 17..20,23. 128-bit program unit, 8 KB page erase.
 * DWT CYCCNT is the standard Cortex-M33 cycle counter.
 */

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* ---- layout ---------------------------------------------------- */
#define FLASH_BASE        0x08000000UL
#define APP_OFFSET        0x4000UL
#define EEPROM_OFFSET     0xE000UL
#define FILENAME_OFFSET   (EEPROM_OFFSET - 32UL)
#define LAYOUT_END        0x10000UL          /* 64K layout cap */
#define PAGE_SIZE         0x2000UL           /* 8 KB */
#define PIN_CODE          0x0FU              /* PA15: A=0, pin 15 */
#define FLASH_SIZE_CODE   0x15U              /* borrowed, see header */
#define BOOTLOADER_PROTOCOL_VERSION 3U       /* deviceInfo byte 8 */
#define BOOTLOADER_RELEASE_VERSION 13U        /* EEPROM byte 2, official
                                              * AM32 version.h role */

/* ---- registers ------------------------------------------------- */
#define RCC_AHB2ENR  (*(volatile uint32_t *)0x44020C8CUL)
#define GPIOA_BASE   0x42020000UL
#define GPIO_MODER   (*(volatile uint32_t *)(GPIOA_BASE + 0x00UL))
#define GPIO_OTYPER  (*(volatile uint32_t *)(GPIOA_BASE + 0x04UL))
#define GPIO_OSPEEDR (*(volatile uint32_t *)(GPIOA_BASE + 0x08UL))
#define GPIO_PUPDR   (*(volatile uint32_t *)(GPIOA_BASE + 0x0CUL))
#define GPIO_IDR     (*(volatile uint32_t *)(GPIOA_BASE + 0x10UL))
#define GPIO_BSRR    (*(volatile uint32_t *)(GPIOA_BASE + 0x18UL))

#define SIG_PIN 15UL
#define LED_PIN 5UL

#define FLASH_REG_BASE 0x40022000UL
#define FLASH_ACR  (*(volatile uint32_t *)(FLASH_REG_BASE + 0x000UL))
#define FLASH_KEYR (*(volatile uint32_t *)(FLASH_REG_BASE + 0x004UL))
#define FLASH_SR   (*(volatile uint32_t *)(FLASH_REG_BASE + 0x020UL))
#define FLASH_CR   (*(volatile uint32_t *)(FLASH_REG_BASE + 0x028UL))
#define FLASH_CCR  (*(volatile uint32_t *)(FLASH_REG_BASE + 0x030UL))
#define FLASH_SR_BSY   (1UL << 0)
#define FLASH_SR_WBNE  (1UL << 1)
#define FLASH_SR_DBNE  (1UL << 3)
#define FLASH_SR_ERRS  ((1UL << 17) | (1UL << 18) | (1UL << 19) | \
                        (1UL << 20) | (1UL << 23))
#define FLASH_CR_LOCK  (1UL << 0)
#define FLASH_CR_PG    (1UL << 1)
#define FLASH_CR_PER   (1UL << 2)
#define FLASH_CR_STRT  (1UL << 5)
#define FLASH_CR_BKSEL (1UL << 31)
#define FLASH_CR_FW   (1UL << 4)
#define FLASH_CR_BER  (1UL << 3)
#define FLASH_CR_MER  (1UL << 15)
#define FLASH_CR_OPS  (FLASH_CR_PG | FLASH_CR_PER | FLASH_CR_BER | \
                       FLASH_CR_MER | FLASH_CR_FW)

#define DEMCR     (*(volatile uint32_t *)0xE000EDFCUL)
#define DWT_CTRL  (*(volatile uint32_t *)0xE0001000UL)
#define DWT_CYCCNT (*(volatile uint32_t *)0xE0001004UL)
#define SCB_VTOR  (*(volatile uint32_t *)0xE000ED08UL)

#define SYSCLK_HZ 48000000UL
#define CYCLES_PER_US (SYSCLK_HZ / 1000000UL)   /* 48 */

/* ---- tiny libc (freestanding) ---------------------------------- */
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
static int bl_memcmp(const void *a, const void *b, uint32_t n)
{
    const uint8_t *x = (const uint8_t *)a;
    const uint8_t *y = (const uint8_t *)b;
    while (n--) {
        if (*x != *y) return (int)*x - (int)*y;
        x++; y++;
    }
    return 0;
}

/* ---- time ------------------------------------------------------ */
static uint32_t now_cycles(void) { return DWT_CYCCNT; }
static uint32_t elapsed_us(uint32_t since_cycles)
{
    return (uint32_t)(now_cycles() - since_cycles) / CYCLES_PER_US;
}
/* Wait until offset_us after t0_cycles (absolute-time edges). */
static void wait_until_us(uint32_t t0_cycles, uint32_t offset_us)
{
    uint32_t target = t0_cycles + offset_us * CYCLES_PER_US;
    while ((int32_t)(now_cycles() - target) < 0) { }
}
static void delay_us(uint32_t us)
{
    wait_until_us(now_cycles(), us);
}

/* ---- LED: one meaning per pattern ------------------------------ */
/* Polarity assumed active-high (Nucleo convention; the
 * 2026-12-26 bench report confirmed ~1 Hz but not duty).
 * Patterns stay distinguishable if inverted. v0.7 split
 * the old ambiguous fast blink (fault vs read-OK vs
 * repeated BAD all looked alike on the bench):
 *   waiting (no session): eight 40 ms blinks per second
 *                         (v0.13 marker; v0.12 seven)
 *                         for up to 3 s, then auto-jump
 *   session active:       500 ms on / 500 ms off
 *   read OK:              double blink 150/150 ms x2
 *   write OK:             solid on 500 ms, then session
 *   flash write:          solid on during PROG
 *   bad command/CRC:      slow blink count by reason,
 *                         200 ms on / 200 ms off:
 *                         2 = CRC, 3 = address/range,
 *                         4 = erase failed,
 *                         5 = unknown/long burst,
 *                         6 = program failed,
 *                         7 = verify failed
 *   fault:                mostly on, 100 ms dark blip
 *                         each second (v0.9; was 40/40,
 *                         indistinguishable from BAD
 *                         retriggered by FC retries)
 * Events are non-blocking (checked in led_update during
 * RX idle) so they never eat a burst. */
static bool led_session;
static uint32_t led_epoch_cycles;
static uint32_t led_event_start_cycles;
static uint32_t led_event_ms;      /* 0 = no event */
static uint32_t led_event_kind;    /* 1 solid, 2 read x2, 3 bad */
static uint32_t led_event_count;   /* BAD blink count */
static bool led_bad_repeat;        /* BAD count repeats
                                    * until next ACK (v0.11) */
static int led_state = -1;
static void led_set(bool on)
{
    if (led_state == (int)on) return;   /* no BSRR hammering */
    led_state = (int)on;
    GPIO_BSRR = on ? (1UL << LED_PIN) : (1UL << (LED_PIN + 16UL));
}
static uint32_t led_last_update_cycles;
static void led_update(void)
{
    /* Throttle: RX wait loops call this every spin;
     * 1 ms resolution is plenty for every pattern and
     * keeps division/GPIO out of the start-edge hunt. */
    uint32_t now = now_cycles();
    if ((uint32_t)(now - led_last_update_cycles) <
        CYCLES_PER_US * 1000UL) {
        return;
    }
    led_last_update_cycles = now;
    if (led_event_ms != 0UL) {
        uint32_t e = elapsed_us(led_event_start_cycles) / 1000UL;
        if (e < led_event_ms) {
            if (led_event_kind == 1UL) {
                led_set(true);
            } else if (led_event_kind == 3UL) {
                /* count blinks, then 1.2 s dark pause
                 * inside the latch (v0.9) so retries
                 * cannot merge counts into continuous
                 * blink */
                led_set(e < led_event_count * 400UL &&
                        (e / 200UL) % 2UL == 0UL);
            } else {
                led_set((e / 150UL) % 2UL == 0UL);
            }
            return;
        }
        if (led_bad_repeat && led_event_kind == 3UL) {
            led_event_start_cycles = now_cycles();
            led_set(true);
            return;
        }
        led_event_ms = 0UL;
        led_epoch_cycles = now_cycles();
    }
    uint32_t t = elapsed_us(led_epoch_cycles) / 1000UL % 1000UL;
    bool on;
    if (led_session) {
        on = t < 500UL;
    } else {
        /* v0.13 marker: eight 40 ms blinks, 100 ms pitch */
        on = t < 800UL && (t % 100UL) < 40UL;
    }
    led_set(on);
}
static void led_event(bool solid, uint32_t ms)
{
    led_bad_repeat = false;
    led_event_kind = solid ? 1UL : 2UL;
    led_event_ms = ms;
    led_event_start_cycles = now_cycles();
    led_set(true);
}
/* Non-blocking slow blink count = rejection reason.
 * (v0.4 lesson: a blocking blink deafens RX while the
 * FC retries, turning one late ACK into a stuck loop;
 * v0.7 lesson: it must also not look like fault.) */
static void led_bad_blink(uint32_t count)
{
    /* Latch (v0.8): FC retries / line noise retriggered
     * BAD faster than the blink period, restarting it
     * every time -- LED looked merely "fast" and the
     * reason count was unreadable, faster still with
     * FC removed (floating line noise). First reason
     * plays out in full; later BADs during the event
     * do not restart it. */
    if (led_event_ms != 0UL &&
        elapsed_us(led_event_start_cycles) / 1000UL <
            led_event_ms) {
        return;
    }
    led_bad_repeat = true;
    led_event_kind = 3UL;
    led_event_count = count;
    led_event_ms = count * 400UL + 1200UL;
    led_event_start_cycles = now_cycles();
    led_set(true);
}
static void fault_blink(void)
{
    /* GPIO may not be configured if fault is very early;
     * configure LED here too, register-direct. */
    RCC_AHB2ENR |= (1UL << 0);
    GPIO_MODER = (GPIO_MODER & ~(3UL << (LED_PIN * 2UL)))
               | (1UL << (LED_PIN * 2UL));
    DEMCR |= (1UL << 24);
    DWT_CTRL |= 1UL;
    for (;;) {
        led_set(true);  delay_us(900000UL);
        led_set(false); delay_us(100000UL);
    }
}
void HardFault_Handler(void)  { fault_blink(); }
void BusFault_Handler(void)   { fault_blink(); }
void MemManage_Handler(void)  { fault_blink(); }
void UsageFault_Handler(void) { fault_blink(); }
void NMI_Handler(void)        { fault_blink(); }

/* ---- devinfo --------------------------------------------------- */
#define DEVINFO_MAGIC1 0x5925e3daUL
#define DEVINFO_MAGIC2 0x4eb863d9UL
static const struct __attribute__((packed)) {
    uint32_t magic1;
    uint32_t magic2;
    uint8_t device_info[9];
    uint8_t length;
    uint8_t address_shift;
    uint16_t firmware_start;
    uint16_t filename_start;
    uint16_t eeprom_start;
    uint16_t tune_start;
} devinfo __attribute__((section(".devinfo"), used)) = {
    DEVINFO_MAGIC1,
    DEVINFO_MAGIC2,
    { '4', '7', '1', PIN_CODE, FLASH_SIZE_CODE, 0x06, 0x06,
      BOOTLOADER_PROTOCOL_VERSION, 0x30 },
    27, /* length = sizeof(devinfo) */
    0, /* ADDRESS_SHIFT */
    (uint16_t)APP_OFFSET,
    (uint16_t)FILENAME_OFFSET,
    (uint16_t)EEPROM_OFFSET,
    (uint16_t)(EEPROM_OFFSET + 48UL),
};
_Static_assert(sizeof(devinfo) == 27, "devinfo layout drifted");

/* File name + version records (v0.3, KKo bench finding:
 * configurator still rejected the app hex in v0.5).
 * Official AM32: app .file_name is a 32 B record directly
 * below EEPROM (EEPROM-32 = +0xDFE0 here), NUL-padded,
 * and the bootloader release version lives in EEPROM
 * byte 2 (written on EEPROM PROG below). The bootloader
 * image also carries the same .file_name record so a
 * ST-LINK flash of bootloader.hex seeds the name the
 * configurator reads back before flashing the app, plus
 * a version string pinned at the end of the bootloader
 * region. Canonical name must match app/main.c exactly:
 * configurator compares hex name vs device name. */
__attribute__((section(".file_name"), used))
static const char file_name[32] = "STM32C5";
__attribute__((section(".bootloader_version"), used))
static const char bootloader_version[] =
    "AM32_STM32C5_BOOTLOADER_V0.13";

/* ---- signal pin ------------------------------------------------ */
static bool sig_read(void)
{
    return (GPIO_IDR & (1UL << SIG_PIN)) != 0UL;
}
static void sig_input(void)
{
    /* input, pull-up (idle high) */
    GPIO_MODER = GPIO_MODER & ~(3UL << (SIG_PIN * 2UL));
    GPIO_PUPDR = (GPIO_PUPDR & ~(3UL << (SIG_PIN * 2UL)))
               | (1UL << (SIG_PIN * 2UL));
}
static void sig_output_high(void)
{
    GPIO_BSRR = (1UL << SIG_PIN);            /* high before output */
    GPIO_OTYPER &= ~(1UL << SIG_PIN);        /* push-pull */
    GPIO_OSPEEDR |= (3UL << (SIG_PIN * 2UL)); /* max drive/slew */
    GPIO_MODER = (GPIO_MODER & ~(3UL << (SIG_PIN * 2UL)))
               | (1UL << (SIG_PIN * 2UL));
}

/* ---- bit timing ------------------------------------------------ */
/* bit period in 1/12 us, default 52.083 us = 19200 baud */
static uint32_t bit_period_x12 = 625UL;
static uint32_t prev_start_cycles;
static bool prev_start_valid;
#define BIT_US_X12 bit_period_x12

static void tx_byte(uint8_t data)
{
    uint32_t t0 = now_cycles();
    GPIO_BSRR = (1UL << (SIG_PIN + 16UL));   /* start bit low */
    for (uint32_t i = 0; i < 8UL; i++) {
        wait_until_us(t0, ((i + 1UL) * BIT_US_X12) / 12UL);
        if (data & 1U) GPIO_BSRR = (1UL << SIG_PIN);
        else           GPIO_BSRR = (1UL << (SIG_PIN + 16UL));
        data >>= 1;
    }
    wait_until_us(t0, (9UL * BIT_US_X12) / 12UL);
    GPIO_BSRR = (1UL << SIG_PIN);            /* stop bit high */
    /* caller holds stop 1 bit time (fix 4) */
}
static void tx_string(const uint8_t *data, uint32_t len)
{
    sig_output_high();
    delay_us(BIT_US_X12 / 12UL);             /* turnaround idle */
    for (uint32_t i = 0; i < len; i++) {
        tx_byte(data[i]);
        delay_us(BIT_US_X12 / 12UL);         /* stop hold */
    }
    sig_input();
}
static void tx_one(uint8_t c) { tx_string(&c, 1UL); }

/* ---- CRC16 (reflected, poly 0xA001) ---------------------------- */
static uint16_t crc16(const uint8_t *p, uint32_t len)
{
    uint16_t ret = 0;
    for (uint32_t i = 0; i < len; i++) {
        uint8_t xb = p[i];
        for (int j = 0; j < 8; j++) {
            if (((xb & 1U) ^ (ret & 1U)) != 0U) {
                ret = (uint16_t)((ret >> 1) ^ 0xA001U);
            } else {
                ret >>= 1;
            }
            xb >>= 1;
        }
    }
    return ret;
}
static bool check_crc(const uint8_t *p, uint32_t len)
{
    uint16_t in = (uint16_t)(p[len] | ((uint16_t)p[len + 1] << 8));
    return in == crc16(p, len);
}

/* ---- flash write ----------------------------------------------- */
static bool flash_wait_idle(uint32_t timeout_us)
{
    uint32_t t0 = now_cycles();
    while ((FLASH_SR & (FLASH_SR_BSY | FLASH_SR_DBNE |
                        FLASH_SR_WBNE)) != 0UL) {
        if (elapsed_us(t0) > timeout_us) return false;
    }
    return true;
}
static bool flash_unlock(void)
{
    if ((FLASH_CR & FLASH_CR_LOCK) == 0UL) return true;
    FLASH_KEYR = 0x45670123UL;
    FLASH_KEYR = 0xCDEF89ABUL;
    return (FLASH_CR & FLASH_CR_LOCK) == 0UL;
}
static void flash_clear_errors(void)
{
    FLASH_CCR = FLASH_SR_ERRS | (1UL << 16); /* errors + EOP */
}
static bool page_blank(uint32_t page_offset);
static bool flash_erase_page(uint32_t offset)
{
    /* 64K layout lives in bank1 pages 0..7 (no bank swap;
     * SWAP_BANK option byte untouched, assumed default).
     * PNB is the page number within the bank. */
    if (!flash_wait_idle(100000UL)) return false;
    flash_clear_errors();
    if (!flash_unlock()) return false;
    uint32_t pnb = offset / PAGE_SIZE;
    /* Clear every other op bit first: PER with PG/BER/
     * MER also set raises PGSERR and cancels both
     * operations (RM0522 6.3.6). */
    FLASH_CR = (FLASH_CR & ~((0x7FUL << 6) | FLASH_CR_BKSEL |
                             (1UL << 29) | FLASH_CR_OPS))
             | (pnb << 6) | FLASH_CR_PER;
    FLASH_CR |= FLASH_CR_STRT;
    bool ok = flash_wait_idle(500000UL);
    FLASH_CR &= ~FLASH_CR_PER;
    if ((FLASH_SR & FLASH_SR_ERRS) != 0UL) ok = false;
    flash_clear_errors();
    if (ok) ok = page_blank(offset);
    return ok;
}
static bool flash_program_128(uint32_t addr, const uint8_t *data16)
{
    if (!flash_wait_idle(100000UL)) return false;
    flash_clear_errors();
    if (!flash_unlock()) return false;
    FLASH_CR = (FLASH_CR & ~FLASH_CR_OPS) | FLASH_CR_PG;
    volatile uint32_t *dst = (volatile uint32_t *)(uintptr_t)addr;
    const uint32_t *src = (const uint32_t *)(const void *)data16;
    /* 128-bit unit: four word writes fill the write buffer */
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
    dst[3] = src[3];
    bool ok = flash_wait_idle(100000UL);
    FLASH_CR &= ~FLASH_CR_PG;
    if ((FLASH_SR & FLASH_SR_ERRS) != 0UL) ok = false;
    flash_clear_errors();
    if (ok) {
        ok = bl_memcmp((const void *)(uintptr_t)addr,
                       data16, 16UL) == 0;
    }
    return ok;
}
static bool page_blank(uint32_t page_offset)
{
    const uint32_t *w = (const uint32_t *)(const void *)
        (uintptr_t)(FLASH_BASE + page_offset);
    for (uint32_t i = 0; i < PAGE_SIZE / 4UL; i++) {
        if (w[i] != 0xFFFFFFFFUL) return false;
    }
    return true;
}
static uint32_t save_flash_bad_reason = 4UL;
/* Pages erased this session (bit = page index). A
 * page-start PROG whose data already matches flash must
 * still erase+rewrite if the page was not erased this
 * session, else later chunks program over old data
 * (v0.11; configurator sends no DevicePageErase). */
static uint32_t page_erased_mask;
static bool write_failed_this_session;
/* Idempotent write (fix 5): identical data ACKs at once,
 * blank page skips erase, erase only at page start.
 * Failure reason for BAD blink: 4 erase, 6 program,
 * 7 final verify (v0.8 split). */
static bool save_flash(const uint8_t *data, uint32_t len,
                       uint32_t offset)
{
    if (len == 0UL || len > 256UL) return false;
    /* Non-16-aligned offsets merge into the surrounding
     * 128-bit units instead of being rejected (v0.7). */
    static uint8_t merged[288];
    uint32_t a0 = offset & ~15UL;
    uint32_t a1 = (offset + len + 15UL) & ~15UL;
    memcpy(merged, (const void *)(uintptr_t)(FLASH_BASE + a0),
           a1 - a0);
    memcpy(merged + (offset - a0), data, len);
    data = merged;
    len = a1 - a0;
    offset = a0;
    const uint8_t *target =
        (const uint8_t *)(uintptr_t)(FLASH_BASE + offset);
    __asm volatile ("dsb" ::: "memory");
    __asm volatile ("isb" ::: "memory");
    bool page_start = (offset % PAGE_SIZE) == 0UL;
    uint32_t page_bit = 1UL << (offset / PAGE_SIZE);
    bool identical = bl_memcmp(target, data, len) == 0;
    if (identical &&
        (!page_start || (page_erased_mask & page_bit) != 0UL ||
         page_blank(offset))) {
        if (page_start) page_erased_mask |= page_bit;
        return true;
    }

    led_set(true);
    bool ok = true;
    save_flash_bad_reason = 4UL;
    if (page_start && !page_blank(offset)) {
        ok = flash_erase_page(offset);
        if (ok) page_erased_mask |= page_bit;
    } else if (page_start) {
        page_erased_mask |= page_bit;
    }
    uint32_t done = 0;
    while (ok && done < len) {
        uint8_t buf[16];
        uint32_t chunk = len - done;
        if (chunk > 16UL) chunk = 16UL;
        /* Tail unit: merge existing bytes past len instead
         * of padding 0xFF over them (partial settings /
         * file-name writes must not clobber neighbours). */
        memcpy(buf, target + done, sizeof(buf));
        memcpy(buf, data + done, chunk);
        /* skip programming an all-FF unit over erased flash */
        bool all_ff = true;
        for (int i = 0; i < 16; i++) {
            if (buf[i] != 0xFFU) { all_ff = false; break; }
        }
        if (!all_ff &&
            bl_memcmp(target + done, buf, sizeof(buf)) != 0) {
            save_flash_bad_reason = 6UL;
            ok = flash_program_128(FLASH_BASE + offset + done, buf);
        }
        done += chunk;
    }
    __asm volatile ("dsb" ::: "memory");
    __asm volatile ("isb" ::: "memory");
    if (ok && bl_memcmp(target, data, len) != 0) {
        save_flash_bad_reason = 7UL;
        ok = false;
    }
    led_epoch_cycles = now_cycles();
    return ok;
}

/* ---- protocol -------------------------------------------------- */
#define CMD_RUN           0x00U
#define CMD_PROG_FLASH    0x01U
#define CMD_ERASE_FLASH   0x02U
#define CMD_READ_FLASH    0x03U
#define CMD_KEEP_ALIVE    0xFDU
#define CMD_SET_BUFFER    0xFEU
#define CMD_SET_ADDRESS   0xFFU
#define ADDR_MAGIC_EEPROM   0x20UL
#define ADDR_MAGIC_FILENAME 0x21UL
#define ADDR_MAGIC_CONTINUE 0x22UL
#define ADDR_MAGIC_DEVINFO  0x23UL

static uint8_t rx_buf[512];
static uint8_t payload_buf[256];
static uint32_t rx_count;
static uint32_t payload_size;
static bool incoming_payload;
static bool initialized;
static uint32_t cur_address;       /* absolute or devinfo ptr */
static bool cur_is_devinfo;
static uint32_t continue_address;
static bool prog_done_this_session;

static void send_ack(void)
{
    led_bad_repeat = false;
    tx_one(0x30U);
}
/* reason = BAD blink count: 3 range, 4 save fail, 5 unknown */
static void send_bad(uint32_t reason)
{
    write_failed_this_session = true;
    tx_one(0xC1U);
    led_bad_blink(reason);
}
static void send_bad_crc(void)
{
    write_failed_this_session = true;
    tx_one(0xC2U);
    led_bad_blink(2UL);
}
/* CRC failure: answer only inside a session. Before
 * BootInit this is DShot garbage / disconnect noise;
 * driving BAD against the FC output was the v0.5
 * bench problem. */
static void crc_fail(void)
{
    if (initialized) send_bad_crc();
}
/* Session recovery (v0.10): a CRC-valid known command
 * proves a real FC even if BootInit was missed (board
 * reset/reflashed between configurator connect and
 * write). Establish the session so write retries get
 * ACK/BAD instead of v0.5 silence forever. */
static void session_recover(void)
{
    if (!initialized) {
        initialized = true;
        page_erased_mask = 0UL;
        write_failed_this_session = false;
        led_session = true;
        led_epoch_cycles = now_cycles();
    }
}
static void send_device_info(void)
{
    /* length byte in devinfo is informational; send the
     * 9 deviceInfo bytes exactly as MCXA174 verified. */
    tx_string(devinfo.device_info, 9UL);
    initialized = true;
    prog_done_this_session = false;
    page_erased_mask = 0UL;
    write_failed_this_session = false;
    led_session = true;
    led_epoch_cycles = now_cycles();
}
static bool writable(uint32_t offset, uint32_t len)
{
    return offset >= APP_OFFSET && len > 0UL &&
           offset + len <= LAYOUT_END && offset + len >= offset;
}

static bool app_vector_valid(void)
{
    uint32_t sp = *(volatile uint32_t *)(uintptr_t)(FLASH_BASE + APP_OFFSET);
    uint32_t pc = *(volatile uint32_t *)(uintptr_t)(FLASH_BASE + APP_OFFSET + 4UL);
    return sp >= 0x20000000UL && sp <= 0x20010000UL &&
           pc >= FLASH_BASE + APP_OFFSET &&
           pc < FLASH_BASE + LAYOUT_END && (pc & 1UL) != 0UL;
}
static void jump_to_app(void)
{
    uint32_t sp = *(volatile uint32_t *)(uintptr_t)(FLASH_BASE + APP_OFFSET);
    uint32_t pc = *(volatile uint32_t *)(uintptr_t)(FLASH_BASE + APP_OFFSET + 4UL);
    if (!app_vector_valid()) {
        send_bad(3UL);
        return;
    }
    sig_input();
    led_set(false);
    SCB_VTOR = FLASH_BASE + APP_OFFSET;
    __asm volatile ("msr msp, %0" :: "r" (sp) : "memory");
    ((void (*)(void))(uintptr_t)pc)();
    fault_blink();
}

static void decode(void)
{
    if (incoming_payload) {
        uint32_t len = payload_size;
        if (rx_count >= len + 2UL && check_crc(rx_buf, len)) {
            memset(payload_buf, 0, sizeof(payload_buf));
            memcpy(payload_buf, rx_buf, len);
            incoming_payload = false;
            send_ack();
        } else {
            incoming_payload = false;
            send_bad_crc();
        }
        return;
    }
    if (rx_count == 0UL) return;
    uint8_t cmd = rx_buf[0];

    /* Long burst: BootInit scan at any offset (fix 6);
     * anything else long gets silence, never 0xC1. */
    if (rx_count > 6UL) {
        for (uint32_t i = 0; i + 8UL < rx_count; i++) {
            if (rx_buf[i] == 13U && rx_buf[i + 1] == 66U &&
                rx_buf[i + 8] == 0x7DU) {
                send_device_info();
                return;
            }
        }
        if (initialized) led_bad_blink(5UL);
        return;
    }

    /* No session yet (v0.10): CRC-valid known commands
     * recover the session (see session_recover);
     * CRC-invalid / unknown input stays silent, so
     * DShot garbage still earns no driven reply and
     * 00 00 00 00 still cannot CMD_RUN into the app. */

    switch (cmd) {
    case CMD_RUN:
        if (!initialized) return;
        if (rx_count == 4UL && rx_buf[1] == 0U &&
            rx_buf[2] == 0U && rx_buf[3] == 0U) {
            /* v0.9: only jump after a successful PROG
             * this session. Garbage decoding as
             * 00 00 00 00 mid-flash otherwise jumps to
             * the app (its LED pattern then looks like
             * continuous fast blink) and configurator
             * sticks at cmd_DeviceWrite. */
            if (prog_done_this_session &&
                !write_failed_this_session) {
                jump_to_app();
            } else {
                send_ack();
            }
        }
        return;
    case CMD_PROG_FLASH: {
        if (rx_count < 4UL || !check_crc(rx_buf, 2UL)) {
            crc_fail(); return;
        }
        session_recover();
        if (cur_is_devinfo ||
            !writable(cur_address - FLASH_BASE, payload_size)) {
            send_bad(3UL); return;
        }
        if (cur_address == FLASH_BASE + EEPROM_OFFSET &&
            payload_size > 2UL) {
            /* official AM32: bootloader owns EEPROM byte 2 */
            payload_buf[2] = (uint8_t)BOOTLOADER_RELEASE_VERSION;
        }
        if (save_flash(payload_buf, payload_size,
                       cur_address - FLASH_BASE)) {
            /* cur_address stays put: an FC PROG retry after
             * a lost ACK must rewrite the same chunk and
             * hit the identical-data fast ACK. Only the
             * CONTINUE magic advances. */
            continue_address = cur_address + payload_size;
            prog_done_this_session = true;
            send_ack();
            led_event(true, 500UL);   /* write OK */
        } else {
            send_bad(save_flash_bad_reason);
        }
        return;
    }
    case CMD_SET_ADDRESS: {
        if (rx_count < 6UL || !check_crc(rx_buf, 4UL)) {
            crc_fail(); return;
        }
        session_recover();
        uint32_t addr = ((uint32_t)rx_buf[2] << 8) | rx_buf[3];
        cur_is_devinfo = false;
        if (addr == ADDR_MAGIC_EEPROM) {
            cur_address = FLASH_BASE + EEPROM_OFFSET;
        } else if (addr == ADDR_MAGIC_FILENAME) {
            cur_address = FLASH_BASE + FILENAME_OFFSET;
        } else if (addr == ADDR_MAGIC_CONTINUE) {
            cur_address = continue_address;
        } else if (addr == ADDR_MAGIC_DEVINFO) {
            cur_address = (uint32_t)(uintptr_t)&devinfo;
            cur_is_devinfo = true;
        } else if (addr < 1024UL) {
            send_bad(3UL); return;
        } else {
            cur_address = FLASH_BASE + addr; /* ADDRESS_SHIFT 0 */
        }
        send_ack();
        return;
    }
    case CMD_SET_BUFFER:
        if (rx_count < 6UL || !check_crc(rx_buf, 4UL)) {
            crc_fail(); return;
        }
        session_recover();
        payload_size = (rx_buf[2] == 1U) ? 256UL : rx_buf[3];
        if (payload_size == 0UL) { send_bad(3UL); return; }
        incoming_payload = true;
        return; /* no ACK, upstream invariant */
    case CMD_KEEP_ALIVE:
        if (rx_count < 4UL || !check_crc(rx_buf, 2UL)) {
            crc_fail(); return;
        }
        session_recover();
        tx_one(0xC1U);
        return;
    case CMD_ERASE_FLASH:
        if (rx_count < 4UL || !check_crc(rx_buf, 2UL)) {
            crc_fail(); return;
        }
        session_recover();
        if (cur_is_devinfo ||
            !writable(cur_address - FLASH_BASE, 1UL)) {
            send_bad(3UL); return;
        }
        /* v0.8: real erase again, but WITHOUT the v0.4
         * idle-drain (the drain was the InitFlash
         * suspect; erase itself was never isolated).
         * Configurator DevicePageErase then absorbs the
         * page erase outside the ~40 ms PROG ACK
         * window; blank page ACKs at once, so an FC
         * erase retry after a late ACK is idempotent.
         * save_flash page-start erase remains fallback. */
        {
            uint32_t off = cur_address - FLASH_BASE;
            uint32_t page = off & ~(PAGE_SIZE - 1UL);
            if (page_blank(page) || flash_erase_page(page)) {
                page_erased_mask |= 1UL << (page / PAGE_SIZE);
                send_ack();
                led_event(true, 500UL);
            } else {
                send_bad(4UL);
            }
        }
        return;
    case CMD_READ_FLASH: {
        if (rx_count < 4UL || !check_crc(rx_buf, 2UL)) {
            crc_fail(); return;
        }
        session_recover();
        if (cur_address == 0UL) { send_bad(3UL); return; }
        uint32_t out_len = rx_buf[1] ? rx_buf[1] : 256UL;
        if (!cur_is_devinfo &&
            (cur_address < FLASH_BASE ||
             cur_address + out_len > FLASH_BASE + LAYOUT_END)) {
            send_bad(3UL); return;
        }
        static uint8_t out[259];
        memcpy(out, (const void *)(uintptr_t)cur_address, out_len);
        uint16_t crc = crc16(out, out_len);
        out[out_len] = (uint8_t)(crc & 0xFFU);
        out[out_len + 1] = (uint8_t)(crc >> 8);
        out[out_len + 2] = 0x30U;
        tx_string(out, out_len + 3UL);
        led_event(false, 600UL);      /* read OK x2 */
        continue_address = cur_address + out_len;
        cur_address = 0UL;
        cur_is_devinfo = false;
        return;
    }
    default:
        if (initialized) send_bad(5UL);
        return;
    }
}

/* ---- RX byte --------------------------------------------------- */
enum rx_result { RX_OK, RX_GAP, RX_FRAMING };
static uint8_t rx_byte;

/* Wait for idle-high then a start edge. Gap >5 bit times
 * mid-message ends the burst; idle waiting keeps the LED
 * pattern running (heartbeat never freezes). */
static enum rx_result rx_one(bool mid_message)
{
    uint32_t t0 = now_cycles();
    while (!sig_read()) {                    /* wait idle high */
        led_update();
        if (elapsed_us(t0) > 20000UL) return RX_GAP;
    }
    t0 = now_cycles();
    while (sig_read()) {                     /* wait start edge */
        led_update();
        /* v0.11: first payload byte gets 12 ms (FC
         * waits 4 ms for a SET_BUFFER ACK that never
         * comes, then sends payload back-to-back);
         * later payload bytes only 2 ms, so an aborted
         * payload ends the burst promptly and the FC
         * retry SET_ADDRESS is never consumed as
         * payload continuation (v0.9 50 ms + resume
         * phase-locked retries). */
        uint32_t gap_us = incoming_payload
                          ? (rx_count == 0UL ? 12000UL : 2000UL)
                          : 5UL * (BIT_US_X12 / 12UL);
        if (mid_message && elapsed_us(t0) > gap_us) {
            return RX_GAP;
        }
        /* v0.13: pre-session idle must not block forever
         * (v0.12 sat here with no FC / PWM signal, LED
         * waiting pattern = continuous fast blink, app
         * never ran). Return so main re-runs the signal
         * autojump check and the 3 s no-session jump.
         * Session/mid-message waits are unchanged. */
        if (!initialized && !mid_message &&
            elapsed_us(t0) > 300000UL) {
            return RX_GAP;
        }
    }
    uint32_t t_edge = now_cycles();

    /* Auto-baud (fixes 1+2): only back-to-back intervals
     * inside 490..550 us (or 980..1100 with one skipped
     * byte), frozen while receiving payload. */
    if (prev_start_valid && !incoming_payload) {
        uint32_t interval = (uint32_t)(t_edge - prev_start_cycles)
                 / CYCLES_PER_US;
        if (interval >= 490UL && interval <= 550UL) {
            bit_period_x12 = interval * 6UL / 5UL;
        } else if (interval >= 980UL && interval <= 1100UL) {
            bit_period_x12 = interval * 3UL / 5UL;
        }
    }
    prev_start_cycles = t_edge;
    prev_start_valid = true;

    wait_until_us(t_edge, BIT_US_X12 / 24UL);
    if (sig_read()) return RX_FRAMING;       /* start must be low */
    uint32_t v = 0;
    for (uint32_t i = 0; i < 8UL; i++) {
        wait_until_us(t_edge,
                      BIT_US_X12 / 24UL +
                      ((i + 1UL) * BIT_US_X12) / 12UL);
        if (sig_read()) v |= (1UL << i);
    }
    wait_until_us(t_edge,
                  BIT_US_X12 / 24UL + (9UL * BIT_US_X12) / 12UL);
    if (!sig_read()) {
        /* late stop bit: wait for rise up to 10.5 bit times */
        uint32_t deadline = (BIT_US_X12 * 21UL) / 24UL;
        while (!sig_read() && elapsed_us(t_edge) < deadline) { }
        if (!sig_read()) return RX_FRAMING;
    }
    rx_byte = (uint8_t)v;
    return RX_OK;
}

/* Expected total length of a known command, 0 = unknown.
 * Streaming decode (v0.7): SET_BUFFER has no ACK and the
 * FC sends the payload right behind it, so command and
 * payload can arrive as one continuous burst with no
 * 5-bit gap. Decoding only on burst gap merged them
 * into a long "garbage" burst and DeviceWrite looped
 * on FC retries (hypothesis matching the v0.6 bench:
 * read OK, write stuck, repeated BAD blink). */
static uint32_t cmd_expected_len(uint8_t cmd)
{
    switch (cmd) {
    case CMD_RUN:
    case CMD_PROG_FLASH:
    case CMD_ERASE_FLASH:
    case CMD_READ_FLASH:
    case CMD_KEEP_ALIVE:
        return 4UL;
    case CMD_SET_BUFFER:
    case CMD_SET_ADDRESS:
        return 6UL;
    default:
        return 0UL;
    }
}

/* v0.12 (2026-12-26 bench: app v0.15 LED frequency
 * showed no obvious change with throttle): the
 * bootloader never auto-jumped, and CMD_RUN only
 * jumps after a successful PROG in the same session
 * (v0.9). So after any reset / power cycle /
 * reconnect the board sat in the bootloader waiting
 * pattern forever and the app never ran -- throttle
 * changes could not move the LED, however good the
 * app decode was. Real AM32/BLHeli bootloaders jump
 * to the app when the signal is not a bootloader
 * session. Discriminator that cannot break the
 * proven configurator path: DShot edges are
 * 0.42..5 us apart (600/300/150), while 19200
 * passthrough bits are 52 us and PWM pulses are
 * >= 4 us wide with >= 100 us spacing. Before any
 * session exists, sample PA15 for up to 250 us
 * (bail on the first slow interval, so a
 * passthrough byte starting inside the sample
 * loses at most its first edge or two -- BootInit
 * leading zeros, never the signature tail);
 * >= 8 edge intervals under 10 us = DShot stream,
 * jump to a valid app at once. Passthrough idle /
 * BootInit / commands never produce 8 such
 * intervals, and once a session exists this check
 * never runs, so search/read/write are untouched.
 * No valid app: stay in bootloader (silent, never
 * drive BAD against the FC output). */
static uint32_t boot_start_cycles;
static void dshot_autojump_check(void)
{
    if (initialized || incoming_payload)
        return;
    if (!app_vector_valid())
        return;
    /* v0.13 (2026-12-26 bench: app v0.18, PWM <=1100
     * no solid LED, fast blink even with FC removed):
     * that fast blink was this bootloader's waiting
     * pattern (7 blinks/s), not the app at all. v0.12
     * autojump only recognised DShot fast edges, and
     * receive_burst blocked forever in rx_one on an
     * idle-high (no FC, pull-up) or PWM line, so the
     * check never even re-ran. Three exits now:
     * (1) DShot fast edges (v0.12, unchanged);
     * (2) PWM-family pulses: idle-LOW >= 1 ms, then a
     *     high pulse 100..2200 us, three such pulses
     *     within 200 ms. Passthrough is idle-high and
     *     its longest low run is ~470 us (0x00 byte),
     *     so it cannot qualify;
     * (3) no session within 3 s of boot: jump to the
     *     valid app (no-FC case -> app no-edge pattern
     *     1 blink / 2 s). Configurator must start its
     *     BootInit search inside the 3 s window after
     *     power/reset; once a session exists none of
     *     this runs, search/read/write untouched. */
    if (elapsed_us(boot_start_cycles) > 3000000UL)
        jump_to_app();              /* never returns */
    static uint32_t pwm_pulses;
    static uint32_t pwm_first_cycles;
    uint32_t t0 = now_cycles();
    uint32_t last_edge = t0;
    uint32_t low_since = t0;
    uint32_t rise = 0;
    bool have_edge = false;
    bool prev = sig_read();
    if (prev)
        low_since = 0;              /* idle-high: no PWM */
    uint32_t fast = 0;
    while (elapsed_us(t0) < 15000UL) {
        bool cur = sig_read();
        uint32_t now = now_cycles();
        if (cur != prev) {
            prev = cur;
            if (have_edge) {
                uint32_t interval = now - last_edge;
                if (interval < 10UL * CYCLES_PER_US) {
                    if (++fast >= 8UL)
                        jump_to_app();
                } else {
                    fast = 0;
                }
            }
            have_edge = true;
            last_edge = now;
            if (cur) {              /* rising */
                rise = (low_since &&
                        now - low_since >=
                            1000UL * CYCLES_PER_US)
                       ? now : 0;
            } else {                /* falling */
                if (rise) {
                    uint32_t width_us =
                        (now - rise) / CYCLES_PER_US;
                    if (width_us >= 100UL &&
                        width_us <= 2200UL) {
                        if (pwm_pulses == 0UL ||
                            elapsed_us(pwm_first_cycles) >
                                200000UL) {
                            pwm_pulses = 1UL;
                            pwm_first_cycles = now;
                        } else if (++pwm_pulses >= 3UL) {
                            jump_to_app();
                        }
                    }
                    rise = 0;
                }
                low_since = now;
            }
        }
        /* Idle-high stable: passthrough / no signal.
         * Bail quickly so a BootInit byte starting now
         * is received by receive_burst, not eaten here
         * (DShot bidir fast edges already counted). */
        if (prev && elapsed_us(last_edge) > 2000UL)
            break;
        if (!prev && !have_edge &&
            elapsed_us(t0) > 2000UL)
            break;                  /* idle-low, no pulse */
    }
    led_update();
}

static void receive_burst(void)
{
    rx_count = 0;
    uint32_t framing_failures = 0;
    for (;;) {
        uint32_t want = incoming_payload ? payload_size + 2UL
                                         : sizeof(rx_buf);
        if (rx_count >= want) break;
        enum rx_result r = rx_one(rx_count > 0UL || incoming_payload);
        if (r == RX_GAP) break;
        if (r == RX_FRAMING) {
            if (++framing_failures <= 32UL) continue;
            break;
        }
        framing_failures = 0;
        rx_buf[rx_count++] = rx_byte;
        /* streaming BootInit hunt (fix 6) */
        if (!initialized && !incoming_payload && rx_count >= 9UL &&
            rx_buf[rx_count - 9UL] == 13U &&
            rx_buf[rx_count - 8UL] == 66U &&
            rx_buf[rx_count - 1UL] == 0x7DU) {
            prev_start_valid = false;
            rx_count = 0UL;
            send_device_info();
            return;
        }
        /* streaming command decode (v0.7) */
        if (!incoming_payload && rx_count >= 1UL) {
            uint32_t exp = cmd_expected_len(rx_buf[0]);
            if (exp != 0UL && rx_count >= exp) {
                decode();
                rx_count = 0UL;
                framing_failures = 0;
                /* SET_BUFFER just armed incoming_payload:
                 * keep receiving the payload that follows
                 * in the same burst. Other commands: the
                 * FC waits for our ACK, so return. */
                if (!incoming_payload) {
                    prev_start_valid = false;
                    return;
                }
            }
        }
        if (incoming_payload && rx_count >= payload_size + 2UL) {
            decode();
            prev_start_valid = false;
            return;
        }
    }
    prev_start_valid = false;   /* never calibrate across bursts */
    if (incoming_payload) {
        if (rx_count >= payload_size + 2UL) {
            decode();
        } else {
            /* Incomplete payload (v0.11): discard, never
             * resume -- a retry SET_ADDRESS must be
             * parsed as a command, not payload. BAD CRC
             * lets the FC fail fast instead of timing
             * out. */
            incoming_payload = false;
            if (initialized) send_bad_crc();
        }
    } else if (rx_count > 0UL) {
        decode();
    }
}

/* ---- startup --------------------------------------------------- */
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
int main(void);
void reset_handler(void)
{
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
    0, 0, 0, 0,                       /* reserved */
    (uint32_t)fault_blink,            /* SVCall */
    (uint32_t)fault_blink,            /* DebugMon */
    0,                                /* reserved */
    (uint32_t)fault_blink,            /* PendSV */
    (uint32_t)fault_blink,            /* SysTick */
};

int main(void)
{
    RCC_AHB2ENR |= (1UL << 0);               /* GPIOA clock */
    (void)RCC_AHB2ENR;
    DEMCR |= (1UL << 24);                    /* TRCENA */
    DWT_CYCCNT = 0UL;
    DWT_CTRL |= 1UL;                         /* CYCCNTENA */

    /* PA4 analog (multibond partner of PA5 on C532EB) */
    GPIO_MODER |= (3UL << (4UL * 2UL));
    /* PA5 LED output push-pull */
    GPIO_OTYPER &= ~(1UL << LED_PIN);
    GPIO_MODER = (GPIO_MODER & ~(3UL << (LED_PIN * 2UL)))
               | (1UL << (LED_PIN * 2UL));
    sig_input();

    /* FLASH_ACR for reset 48 MHz (RM0522 Table 20,
     * 34-68 MHz row): LATENCY 1 WS, WRHIGHFREQ 0.
     * Reset value 0x27 is LATENCY 7 + WRHIGHFREQ 2
     * (136-144 MHz row); too-lax WRHIGHFREQ stretches
     * program/erase timing (v0.8 suspect for the
     * DeviceWrite 1% stall). No flash operation is
     * ongoing at startup, so ACR may be written. */
    FLASH_ACR = (FLASH_ACR & ~((3UL << 4) | 0xFUL)) | 1UL;
    (void)FLASH_ACR;

    led_epoch_cycles = now_cycles();
    boot_start_cycles = now_cycles();
    for (;;) {
        dshot_autojump_check();
        receive_burst();
    }
}
