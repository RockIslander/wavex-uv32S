/* uv32-fw: WaveX Scanner (wavex_scanner branch), receive-only firmware for the Baofeng UV-32.
 * Based on the listen-only build: all transmit code, TEXT, speech output, the DTMF app and VOX
 * are removed. Loaded through the radio's update loader at 0x08001000; the loader is not touched.
 *
 * Hardware facts are in ../docs/HARDWARE.md (taken from the factory program; receive, screen and keys
 * confirmed on the radio). The FM broadcast part follows the factory routines 0x0800889C
 * (start-up) and 0x0800DA6C (tune) and is not yet confirmed on the radio.
 */
#include <stdint.h>

#define R32(a) (*(volatile uint32_t *)(a))
#define R16(a) (*(volatile uint16_t *)(a))

#define GPIOA 0x48000000u
#define GPIOB 0x48000400u
#define GPIOC 0x48000800u
#define GPIOD 0x48000C00u
#define GPIOF 0x48001400u
#define MODER   0x00
#define OTYPER  0x04
#define OSPEEDR 0x08
#define PUPDR   0x0C
#define IDR     0x10
#define ODR     0x14
#define BSRR    0x18
#define BRR     0x28
#define RCC_AHBENR R32(0x40021014u)

#define SYST_CSR R32(0xE000E010u)
#define SYST_RVR R32(0xE000E014u)
#define SYST_CVR R32(0xE000E018u)
#define SCB_AIRCR R32(0xE000ED0Cu)

#define U_ISR R32(0x4001381Cu)
#define U_ICR R32(0x40013820u)
#define U_RDR R32(0x40013824u)
#define U_TDR R32(0x40013828u)

#define LCD_CS  (1u << 10)   /* PC10 */
#define LCD_DC  (1u << 11)   /* PC11 */
#define LCD_WR  (1u << 12)   /* PC12 */
#define LCD_RST (1u << 6)    /* PF6 */
#define LCD_BL  (1u << 4)    /* PA4 */
#define WIDTH  240u
#define HEIGHT 320u

/* ---- serial port, exactly as the loader left it ---------------------------------- */
static uint32_t hist_hi, hist_lo;

static void restart(void)
{
    SCB_AIRCR = 0x05FA0004u;
    for (;;)
        ;
}

/* The cable port's bytes arrive by interrupt into a small ring, so the CPU can sleep between
   main-loop passes. poll() takes them out and watches for the loader's "enter update mode" frame
   (AA 42 00 00 00 83 F4 EF) and the website's run of FF bytes. */
static volatile uint8_t cq[64];
static volatile uint32_t cq_w;
static uint32_t cq_r;
static uint8_t lk_cable;                           /* the cable link (Tools or website) reads the ring itself */
static uint32_t lk_ff;
static void poll(void)
{
    if (lk_cable)
        return;
    while (cq_r != cq_w && lk_ff < 24u) {          /* stop at a full knock: the link reads the bytes behind it */
        uint32_t b = cq[cq_r & 63u];
        cq_r++;
        hist_hi = (hist_hi << 8) | (hist_lo >> 24);
        hist_lo = (hist_lo << 8) | b;
        lk_ff = b == 0xFFu ? lk_ff + 1u : 0;        /* 8.5: a run of FF bytes is wavexradio.com knocking */
        if (hist_hi == 0xAA420000u && hist_lo == 0x0083F4EFu)
            restart();
    }
}
static void cq_clear(void)                         /* empty the cable ring; safe with the interrupt live */
{
    uint32_t pm;
    __asm__ volatile("mrs %0, primask" : "=r"(pm));
    __asm__ volatile("cpsid i");
    cq_r = cq_w = 0;
    __asm__ volatile("msr primask, %0" : : "r"(pm));
}

static volatile uint32_t u1q_r, u1q_w, u1q_on;  /* Bluetooth: bytes go out by interrupt (the module's serial is slow) */
static volatile uint8_t u1q[256];
static void put(uint32_t c)
{
    if (u1q_on) {
        uint32_t pm;
        __asm__ volatile("mrs %0, primask" : "=r"(pm));
        while (u1q_w - u1q_r >= 255u)             /* full: wait, or send one ourselves if interrupts are off */
            if ((pm & 1u) && (U_ISR & 0x80u)) {
                U_TDR = u1q[u1q_r & 255u];
                u1q_r++;
            }
        u1q[u1q_w & 255u] = (uint8_t)c;
        u1q_w++;
        R32(0x40013800u) |= 0x80u;               /* the send interrupt */
        return;
    }
    while (!(U_ISR & 0x80u))
        ;
    U_TDR = c & 0xFFu;
}

static void puts_(const char *s)
{
    while (*s)
        put((uint8_t)*s++);
}

static void put_hex(uint32_t v, int digits)
{
    for (int i = (digits - 1) * 4; i >= 0; i -= 4)
        put("0123456789abcdef"[(v >> i) & 15u]);
}

static void eol(void)
{
    put('\r');
    put('\n');
}

static void say(const char *s)
{
    put('#');
    puts_(s);
    eol();
}

static void delay_ms(uint32_t ms)
{
    while (ms--) {
        while (!(SYST_CSR & 0x10000u))
            poll();
    }
}

/* Two milliseconds with the processor asleep. SysTick's interrupt only wakes it (its jump-table
   handler, idle_isr, does nothing); the cable, GPS and Bluetooth interrupts run at once, so their
   bytes are collected while the CPU sleeps. */
static void ps_doze(void)
{
    uint32_t n = 2;
    SYST_CSR = 7;                                  /* tick interrupts on: the tick wakes the WFI below */
    while (n) {
        __asm__ volatile("dsb\n wfi");
        if (SYST_CSR & 0x10000u)                   /* COUNTFLAG clears on this read */
            n--;
    }
    SYST_CSR = 5;
    R32(0xE000ED04u) = 1u << 25;                   /* no tick left pending */
}

/* ---- pins ---------------------------------------------------------------------------- */
static void make_output(uint32_t port, uint32_t pin)
{
    uint32_t sh = pin * 2u;
    R32(port + OTYPER) &= ~(1u << pin);
    R32(port + OSPEEDR) |= 3u << sh;
    R32(port + PUPDR) &= ~(3u << sh);
    R32(port + MODER) = (R32(port + MODER) & ~(3u << sh)) | (1u << sh);
}

static void make_input_pullup(uint32_t port, uint32_t pin)
{
    uint32_t sh = pin * 2u;
    R32(port + MODER) &= ~(3u << sh);
    R32(port + PUPDR) = (R32(port + PUPDR) & ~(3u << sh)) | (1u << sh);
}

static void pins_init(void)
{
    RCC_AHBENR |= (1u << 17) | (1u << 18) | (1u << 19) | (1u << 20) | (1u << 22);   /* ports A, B, C, D, F */
    (void)RCC_AHBENR;
    R32(GPIOA + BRR) = LCD_BL;
    R32(GPIOC + BSRR) = LCD_CS | LCD_DC | LCD_WR;
    R32(GPIOF + BSRR) = LCD_RST;
    for (uint32_t i = 8; i < 16; i++)
        make_output(GPIOB, i);
    make_output(GPIOC, 10);
    make_output(GPIOC, 11);
    make_output(GPIOC, 12);
    make_output(GPIOF, 6);
    make_output(GPIOA, 4);
    for (uint32_t i = 2; i < 6; i++)             /* keypad columns */
        make_input_pullup(GPIOB, i);
    make_input_pullup(GPIOF, 7);                 /* the two keys with their own pins */
    make_input_pullup(GPIOD, 2);
}

/* ---- screen bus: the same order of edges as the factory program ------------------- */
static inline void bus(uint32_t b)
{
    R16(GPIOB + ODR) = (uint16_t)((R16(GPIOB + ODR) & 0x00FFu) | (b << 8));
}

static void wr_byte(uint32_t b)
{
    R32(GPIOC + BRR) = LCD_WR;
    bus(b);
    __asm__ volatile("nop");
    R32(GPIOC + BSRR) = LCD_WR;
}

static void lcd_cmd(uint32_t c)
{
    R32(GPIOC + BRR) = LCD_CS;
    R32(GPIOC + BRR) = LCD_DC;
    wr_byte(c);
    R32(GPIOC + BSRR) = LCD_CS;
}

static void lcd_data(uint32_t d)
{
    R32(GPIOC + BRR) = LCD_CS;
    R32(GPIOC + BSRR) = LCD_DC;
    wr_byte(d);
    R32(GPIOC + BSRR) = LCD_CS;
}

static void lcd_data16(uint32_t d)
{
    lcd_data(d >> 8);
    lcd_data(d & 0xFFu);
}

static const uint8_t init_seq[] = {
    0xB2, 5, 0x05, 0x05, 0x00, 0x33, 0x33,
    0xB7, 1, 0x35,
    0xC0, 1, 0x2C,
    0xC2, 1, 0x01,
    0xC3, 1, 0x0F,
    0xC4, 1, 0x20,
    0xC6, 1, 0x11,
    0xD0, 2, 0xA4, 0xA1,
    0xE8, 1, 0x03,
    0xE9, 3, 0x09, 0x09, 0x08,
    0xBB, 1, 0x3F,
    0xE0, 14, 0xD0, 0x05, 0x09, 0x09, 0x08, 0x14, 0x28, 0x33, 0x3F, 0x07, 0x13, 0x14, 0x28, 0x30,
    0xE1, 14, 0xD0, 0x05, 0x09, 0x09, 0x08, 0x03, 0x24, 0x32, 0x32, 0x3B, 0x14, 0x13, 0x28, 0x2F,
    0x36, 1, 0xC0,
    0x3A, 1, 0x05,
    0x21, 0,
    0x29, 0
};

static void lcd_init(void)
{
    R32(GPIOF + BSRR) = LCD_RST;
    delay_ms(5);
    R32(GPIOF + BRR) = LCD_RST;
    delay_ms(15);
    R32(GPIOF + BSRR) = LCD_RST;
    delay_ms(150);
    lcd_cmd(0x11);
    delay_ms(150);
    for (uint32_t i = 0; i < sizeof init_seq;) {
        uint32_t n;
        lcd_cmd(init_seq[i++]);
        for (n = init_seq[i++]; n; n--)
            lcd_data(init_seq[i++]);
    }
}

static uint32_t cx(uint32_t c);
static void lcd_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color)
{
    color = cx(color);
    if (!w || !h || x >= WIDTH || y >= HEIGHT)
        return;
    if (x + w > WIDTH)
        w = WIDTH - x;
    if (y + h > HEIGHT)
        h = HEIGHT - y;
    lcd_cmd(0x2A);
    lcd_data16(x);
    lcd_data16(x + w - 1);
    lcd_cmd(0x2B);
    lcd_data16(y);
    lcd_data16(y + h - 1);
    lcd_cmd(0x2C);
    R32(GPIOC + BRR) = LCD_CS;
    R32(GPIOC + BSRR) = LCD_DC;
    for (uint32_t n = w * h; n; n--) {
        wr_byte(color >> 8);
        wr_byte(color & 0xFFu);
    }
    R32(GPIOC + BSRR) = LCD_CS;
}

#include "fonts.h"

/* ---- keys ---------------------------------------------------------------------------- */
#define K_NONE  0xFFu
#define K_MULTI 0xFEu
#define K_SIDE0 0x20u                         /* PF7 */
#define K_SIDE1 0x21u                         /* PD2 */

static void settle(void)
{
    for (volatile uint32_t i = 0; i < 400u; i++)
        ;
}

/* The key held down: row * 4 + column for the matrix (row 0 = the two keys wired to ground,
   rows 1-4 = PB12-PB15; columns 0-3 = PB2-PB5), K_SIDE0/1 for the two single keys, K_MULTI if
   more than one is down, or K_NONE. Every row is looked at, so two keys are never mistaken
   for one. */
static uint32_t scan(void)
{
    uint32_t found = K_NONE, count = 0, ground;
    if (!(R16(GPIOF + IDR) & (1u << 7))) {
        found = K_SIDE0;
        count++;
    }
    if (!(R16(GPIOD + IDR) & (1u << 2))) {
        found = K_SIDE1;
        count++;
    }
    R32(GPIOB + BSRR) = 0xF000u;                 /* no row driven: only the keys wired to ground show */
    settle();
    ground = (~(uint32_t)R16(GPIOB + IDR) >> 2) & 0xFu;
    for (uint32_t c = 0; c < 4; c++)
        if ((ground >> c) & 1u) {
            found = c;
            count++;
        }
    for (uint32_t r = 1; r < 5; r++) {
        R32(GPIOB + BSRR) = 0xF000u;
        R32(GPIOB + BRR) = 0x0800u << r;         /* row 1 = PB12 ... row 4 = PB15 */
        settle();
        uint32_t v = (~(uint32_t)R16(GPIOB + IDR) >> 2) & 0xFu & ~ground;
        for (uint32_t c = 0; c < 4; c++)
            if ((v >> c) & 1u) {
                found = r * 4 + c;
                count++;
            }
    }
    R32(GPIOB + BSRR) = 0xF000u;                 /* leave the lines high, as the screen bus idles */
    return count > 1 ? K_MULTI : found;
}


/* ---- radio chip bus, same order of edges as the factory routines 0x0800F868 / 0x0800F3A0 ---- */
#define RF_SCK (1u << 13)
#define RF_SDA (1u << 14)
#define RF_SCN (1u << 15)
#define RX_A   (1u << 0)      /* PC0 */
#define TX_A   (1u << 1)      /* PC1: never driven high here */
#define TX_B   (1u << 2)      /* PC2: never driven high here */
#define RX_B   (1u << 3)      /* PC3 */
#define SPK    (1u << 4)      /* PC4 */
#define LAMP   (1u << 7)      /* PC7 */

static void rf_wait(void)
{
    for (volatile uint32_t i = 0; i < 30u; i++)
        ;
}

static void rf_byte(uint32_t b)
{
    for (uint32_t i = 0; i < 8; i++, b <<= 1) {
        R32(GPIOC + BRR) = RF_SCK;
        if (b & 0x80u)
            R32(GPIOC + BSRR) = RF_SDA;
        else
            R32(GPIOC + BRR) = RF_SDA;
        rf_wait();
        R32(GPIOC + BSRR) = RF_SCK;
        rf_wait();
    }
}

static void rf_end(void)
{
    R32(GPIOC + BSRR) = RF_SCN;
    rf_wait();
    R32(GPIOC + BRR) = RF_SCK | RF_SDA;
}

static void rf_write(uint32_t reg, uint32_t val)
{
    R32(GPIOC + BRR) = RF_SCN;
    rf_wait();
    rf_byte(reg);
    rf_byte(val >> 8);
    rf_byte(val);
    rf_end();
}

static uint32_t rf_read(uint32_t reg)
{
    uint32_t v = 0;
    R32(GPIOC + BRR) = RF_SCN;
    rf_wait();
    rf_byte(reg | 0x80u);
    R32(GPIOC + BRR) = RF_SCK;
    rf_wait();
    R32(GPIOC + MODER) &= ~(3u << 28);            /* data line becomes an input */
    for (uint32_t i = 0; i < 16; i++) {
        R32(GPIOC + BSRR) = RF_SCK;
        rf_wait();
        v = (v << 1) | ((R16(GPIOC + IDR) >> 14) & 1u);
        R32(GPIOC + BRR) = RF_SCK;
        rf_wait();
    }
    R32(GPIOC + MODER) |= 1u << 28;               /* and an output again, as the factory routine does */
    rf_end();
    return v;
}

/* What the factory start-up routine (0x0800DE00) writes, in its order. */
static const uint8_t rf_init_seq[] = {      /* register, value high, value low */
    0x00,0x80,0x00,0x00,0x00,0x00,0x37,0x9d,0x1f,0x10,0x03,0x18,0x11,0x03,0x3a,0x12,0x03,0xdb,0x13,0x03,0xde,0x14,0x02,0x10,0x49,0x2a,0x32,0x7b,0x73,0xdc,0x17,0x78,0x29,0x1c,0x04,0x22,0x1d,0x2a,0xab,0x1e,0x4c,0x58,0x1f,0x16,0x57,0x3e,0x94,0xc6,0x73,0x66,0x81,0x77,0x88,0xef,0x28,0x0b,0x40,0x29,0xaa,0x00,0x2a,0x66,0x00,0x2c,0x00,0x22,0x2f,0x98,0x90,0x53,0x20,0x28,0x7e,0x30,0x3e,0x19,0x10,0x41,0x3a,0x9a,0x7c,0x46,0x60,0x50,0x4d,0xa0,0x15,0x4e,0x5c,0x10,0x4f,0x2a,0x28,0x4c,0xe5,0x20,0x25,0x6d,0xba,0xff,0x00,0x00,0x7d,0xe9,0x12,0x48,0xb3,0xff,0x09,0x00,0x6f,0x09,0x10,0x6b,0x09,0x20,0x67,0x09,0x30,0x62,0x09,0x40,0x50,0x09,0x50,0x47,0x09,0x60,0x3a,0x09,0x70,0x2c,0x09,0x80,0x41,0x09,0x90,0x37,0x09,0xa0,0x25,0x09,0xb0,0x17,0x09,0xc0,0xe4,0x09,0xd0,0xcb,0x09,0xe0,0xb5,0x09,0xf0,0x9f,0x74,0xfe,0xf0,0x44,0x8d,0x8f,0x45,0x33,0x59
};

#ifndef WX_PAGER                                   /* 8.5b: the POCSAG pager (contributed, issue #12/#13): off unless built with WX_PAGER=1 */
#define WX_PAGER 0
#endif
/* wavex_scanner: receive-only scanner firmware, based on the listen-only WaveX 10.3s build.
   Transmit, TEXT messaging, speech output and the DTMF app are removed.  The scanner apps
   (Range, Satellite Doppler, Counter, Tools) are always built in. */

/* ---- small helpers ----------------------------------------------------------------------- */
/* The core has no divide instruction and there is no library: plain long division. */
static uint32_t __attribute__((noinline)) udiv(uint32_t n, uint32_t d, uint32_t *rem)
{
    uint32_t q = 0, r = 0;
    for (uint32_t i = 32; i--;) {
        r = (r << 1) | ((n >> i) & 1u);
        q <<= 1;
        if (r >= d) {
            r -= d;
            q |= 1u;
        }
    }
    *rem = r;
    return q;
}

/* ---- text -------------------------------------------------------------------------------- */
/* palette from the design: background 0B0F14, text F2F5F7, secondary A9B4BE, cyan 2DD4BF, blue 3B82F6,
   green 22C55E, yellow FACC15, red EF4444 */
#define C_BG    0x20u   /* 0x0000 black, as iOS dark mode */
#define C_BAR   0x21u   /* 0x0000 */
#define C_TILE  0x22u   /* 0x18E3 iOS-style card #1C1C1E */
#define C_TEXT  0x23u   /* 0xFFFF */
#define C_DIM   0x24u   /* 0x8C72 #8E8E93 */
#define C_FREQ  0x25u   /* 0xFE62 */
#define C_GREEN 0x26u   /* 0x368B #30D158 */
#define C_RED   0x27u   /* 0xF904 #FF453A */
#define C_CYAN  0x28u   /* 0x2EB7 */
#define C_BLUE  0x29u   /* 0x0C3F #0A84FF */
#define C_YEL   0x2Au   /* 0xFE62 */
#define C_SEG   0x2Bu   /* 0x39C7 #3A3A3C */
#define C_ORNG  0x2Cu   /* 0xFBE0 #FF9F0A */
#define C_PURP  0x2Du   /* 0xBADE #BF5AF2 */
#define C_GROUP 0x2Eu   /* 0x2965 #2C2C2E */
#define C_WALL  0x2Fu   /* 0x0000 top band (black) */
#define C_SELR  0x30u   /* 0x4A69 selected settings row */
#define C_ACCENT 0x31u
/* 8.5: a colour is either one of these palette numbers (0x20 + n: as RGB565 that would be an all but black blue
   nobody draws with) or plain RGB565. The two places that put pixels on the screen (lcd_rect, text) look
   palette numbers up in pal[], so a theme can change every colour. */
#define PAL_N 18u
static uint16_t pal[PAL_N];
static const uint16_t pal0[PAL_N - 1u] = { 0x0000, 0x0000, 0x18E3, 0xFFFF, 0x8C72, 0xFE62, 0x368B, 0xF904, 0x2EB7, 0x0C3F, 0xFE62, 0x39C7, 0xFBE0, 0xBADE, 0x2965, 0x0000, 0x4A69 };
static uint32_t cx(uint32_t c)
{
    return (c >> 5) == 1u ? pal[c & 31u] : c;
}

/* The clicking knob: both lines flip on each click; the one that moves first gives the direction
   (PC9 first = clockwise). Looked at often, also while drawing, so quick turns are not lost. */
static uint32_t knob, knob_pending;
static int32_t knob_turned;

static void knob_poll(void)
{
    uint32_t now = (R16(GPIOC + IDR) >> 8) & 3u;
    if (now == knob)
        return;
    if (!knob_pending) {
        uint32_t diff = now ^ knob;
        knob_pending = diff == 2u ? 1 : diff == 1u ? 2 : 0;
    }
    knob = now;
    if ((now == 0u || now == 3u) && knob_pending) {
        knob_turned += knob_pending == 1 ? 1 : -1;
        knob_pending = 0;
    }
}

static uint32_t big_text;                         /* small text drawn in the medium size. 7.1: one font set (the
                                                     bold one); the light set went to make room (18 KB) */
#define F_BIG F0_BIG
#define F_MED F0_MED
#define F_SML (*(big_text ? &F0_MED : &F0_SML))
#define SML_W (big_text ? 11u : 8u)
#define F_S8 F0_SML                                /* always the small size: the card layout needs it */

static void lcd_window(uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    lcd_cmd(0x2A);
    lcd_data16(x);
    lcd_data16(x + w - 1);
    lcd_cmd(0x2B);
    lcd_data16(y);
    lcd_data16(y + h - 1);
    lcd_cmd(0x2C);
    R32(GPIOC + BRR) = LCD_CS;
    R32(GPIOC + BSRR) = LCD_DC;
}

/* Whole screen to black, quickly: the data lines stay at zero and only the write line toggles. */
static void lcd_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
static void lcd_clear(void)                       /* the whole screen in the background colour */
{
    lcd_rect(0, 0, WIDTH, HEIGHT, C_BG);
}

/* one colour channel, a of 3 parts foreground */
static uint32_t mix(uint32_t f, uint32_t b, uint32_t a)
{
    return ((f * a + b * (3u - a)) * 171u) >> 9;
}

static void text(const Font *f, uint32_t x, uint32_t y, const char *s, uint32_t fg, uint32_t bg)
{
    uint32_t sh[4];
    fg = cx(fg);
    bg = cx(bg);
    for (uint32_t a = 0; a < 4; a++)
        sh[a] = (mix(fg >> 11, bg >> 11, a) << 11) | (mix((fg >> 5) & 63u, (bg >> 5) & 63u, a) << 5) | mix(fg & 31u, bg & 31u, a);
    for (; *s; s++, x += f->w) {
        uint32_t c = (uint8_t)*s - f->first, acc = 0, left = 0, i = 0, a = 0, b = 0;
        if (x + f->w > WIDTH)
            break;
        if (c < f->count) {                        /* outside the font: blank. 8.5b: the glyph's kept bytes are */
            a = f->lead[c];                        /* a .. b of its full cell; the rest is background */
            b = a + f->off[c + 1u] - f->off[c];
        }
        const uint8_t *p = f->bits + (c < f->count ? f->off[c] : 0u) - a;
        knob_poll();
        lcd_window(x, y, f->w, f->h);
        for (uint32_t n = (uint32_t)f->w * f->h; n; n--) {
            if (!left) {
                acc = i >= a && i < b ? p[i] : 0u;
                i++;
                left = 4;
            }
            uint32_t px = sh[(acc >> 6) & 3u];
            acc <<= 2;
            left--;
            wr_byte(px >> 8);
            wr_byte(px & 0xFFu);
        }
        R32(GPIOC + BSRR) = LCD_CS;
    }
}

/* Key hints and other fine print: left out when the large text size is chosen (no room). */
static void hint(uint32_t x, uint32_t y, const char *s)
{
    if (!big_text)
        text(&F_SML, x, y, s, C_DIM, C_BG);
}

static char ln[32];

static void ln_clear(uint32_t n)
{
    for (uint32_t i = 0; i < sizeof ln; i++)
        ln[i] = i < n ? ' ' : 0;
}

static void ln_str(uint32_t at, const char *s)
{
    while (*s && at < sizeof ln - 1)
        ln[at++] = *s++;
}

static void ln_num(uint32_t at, uint32_t v, uint32_t n, char pad)
{
    for (uint32_t i = n; i--;) {
        uint32_t r;
        v = udiv(v, 10, &r);
        ln[at + i] = (char)('0' + r);
        if (!v && i) {
            while (i--)
                ln[at + i] = pad;
            break;
        }
    }
}

/* ---- battery: converter channel 1 (PA1), register sequence as the factory routines 0x080130C8 and
   0x08009788 use it. Every wait has a limit, so a converter that never answers cannot hang the radio. */
#define ADC_ISR    R32(0x40012400u)
#define ADC_CR     R32(0x40012408u)
#define ADC_CFGR1  R32(0x4001240Cu)
#define ADC_SMPR   R32(0x40012414u)
#define ADC_CHSELR R32(0x40012428u)
#define ADC_DR     R32(0x40012440u)
static uint32_t batt, adc_ok;                     /* batt: 8-bit reading, 0 = none */

static uint32_t adc_wait(volatile uint32_t *reg, uint32_t mask, uint32_t set)
{
    for (uint32_t i = 0; i < 200000u; i++)
        if (((*reg & mask) != 0) == set)
            return 1;
    return 0;
}

static void batt_init(void)
{
    R32(0x40021018u) |= 1u << 9;                  /* converter clock on, then a reset pulse */
    R32(0x4002100Cu) |= 1u << 9;
    R32(0x4002100Cu) &= ~(1u << 9);
    R32(GPIOA + MODER) |= 3u << 2;                /* PA1 (battery) analogue; PA0 (microphone) is not used */
    ADC_CFGR1 = 0;
    ADC_CHSELR = 2;
    ADC_SMPR = 7;
    ADC_CR = 0x80000000u;                         /* self-calibration */
    if (!adc_wait(&ADC_CR, 0x80000000u, 0))
        return;
    ADC_CR |= 1u;
    if (!adc_wait(&ADC_ISR, 1u, 1))
        return;
    adc_ok = 1;
}

/* One 8-bit conversion of the given channel mask (2 = PA1 battery, 1 = PA0), or 0x100 if it failed. */
static uint32_t adc_sample(uint32_t chsel)
{
    if (!adc_ok)
        return 0x100;
    ADC_CHSELR = 0;
    ADC_CHSELR = chsel;
    ADC_SMPR = 7;
    ADC_CR |= 4u;
    if (!adc_wait(&ADC_ISR, 4u, 1)) {
        adc_ok = 0;
        return 0x100;
    }
    ADC_ISR = 4u;
    return (ADC_DR >> 4) & 0xFFu;
}

static void batt_read(void)
{
    uint32_t v = adc_sample(2);
    batt = v < 0x100u ? v : 0;
}

/* A fully charged pack reads 174 on the test radio. Taking full as 8.4 V (two lithium cells), one count is
   8.4 / 174 V; the bar runs from 135 (about 6.5 V, empty) to 172. */
static uint32_t batt_bar(void)
{
    uint32_t v = batt > 135u ? batt - 135u : 0;
    v = (v * 20u * 886u) >> 15;                   /* x 20 / 37 */
    return v > 20u ? 20u : v;
}

static uint32_t batt_pct(void)                    /* charge, 0 to 100 % */
{
    uint32_t v = batt > 135u ? batt - 135u : 0;
    v = (v * 100u * 886u) >> 15;                  /* x 100 / 37 */
    return v > 100u ? 100u : v;
}

__attribute__((unused)) static uint32_t batt_tenths(void)                 /* volts x 10 */
{
    return (batt * 84u * 377u) >> 16;             /* x 84 / 174 */
}

/* ---- FM broadcast chip: two-wire bus on PF4 (data) / PF5 (clock), device byte 0x60 ---------- */
#define FM_SDA (1u << 4)
#define FM_SCL (1u << 5)
#define FM_SEL (1u << 13)     /* PA13: the factory program takes it low for FM broadcast, high otherwise */

static void fm_wait(void)
{
    for (volatile uint32_t i = 0; i < 40u; i++)
        ;
}

static uint8_t fm_dev;   /* 8.2: FM chip address: 0 = 0x60 (most radios), 1 = 0x22 (the RDA5807M standard address, older batch) */
static uint8_t fm_nak;   /* the last address byte got no answer */
#define FM_DEV (fm_dev ? 0x22u : 0x60u)
static uint32_t fm_byte(uint32_t b)
{
    uint32_t nak;
    for (uint32_t i = 0; i < 8; i++, b <<= 1) {
        R32(GPIOF + ((b & 0x80u) ? BSRR : BRR)) = FM_SDA;
        fm_wait();
        R32(GPIOF + BSRR) = FM_SCL;
        fm_wait();
        R32(GPIOF + BRR) = FM_SCL;
        fm_wait();
    }
    R32(GPIOF + 0x0C) = (R32(GPIOF + 0x0C) & ~(3u << 8)) | (1u << 8);   /* pull-up: no chip = no answer */
    R32(GPIOF + MODER) &= ~(3u << 8);             /* let the chip answer */
    fm_wait();
    R32(GPIOF + BSRR) = FM_SCL;
    fm_wait();
    nak = (R32(GPIOF + IDR) >> 4) & 1u;
    R32(GPIOF + 0x0C) &= ~(3u << 8);
    R32(GPIOF + BRR) = FM_SCL;
    R32(GPIOF + BRR) = FM_SDA;
    R32(GPIOF + MODER) |= 1u << 8;
    fm_wait();
    return nak;
}

static void __attribute__((noinline)) fm_start(void)
{
    R32(GPIOF + BSRR) = FM_SDA;
    fm_wait();
    R32(GPIOF + BSRR) = FM_SCL;
    fm_wait();
    R32(GPIOF + BRR) = FM_SDA;                    /* start (also the repeated start of a read) */
    fm_wait();
    R32(GPIOF + BRR) = FM_SCL;
    fm_wait();
}
static void __attribute__((noinline)) fm_stop(void)
{
    R32(GPIOF + BRR) = FM_SDA;
    fm_wait();
    R32(GPIOF + BSRR) = FM_SCL;
    fm_wait();
    R32(GPIOF + BSRR) = FM_SDA;                   /* stop */
    fm_wait();
}
static void fm_write(uint32_t reg, uint32_t val)
{
    fm_start();
    fm_nak = (uint8_t)fm_byte(FM_DEV);
    fm_byte(reg);
    fm_byte(val >> 8);
    fm_byte(val);
    fm_stop();
}

static uint32_t fm_rbyte(uint32_t last)
{
    uint32_t v = 0;
    R32(GPIOF + MODER) &= ~(3u << 8);             /* data line: input */
    for (uint32_t i = 0; i < 8; i++) {
        fm_wait();
        R32(GPIOF + BSRR) = FM_SCL;
        fm_wait();
        v = (v << 1) | ((R32(GPIOF + IDR) >> 4) & 1u);
        R32(GPIOF + BRR) = FM_SCL;
    }
    R32(GPIOF + (last ? BSRR : BRR)) = FM_SDA;    /* acknowledge, or not after the last byte */
    R32(GPIOF + MODER) |= 1u << 8;
    fm_wait();
    R32(GPIOF + BSRR) = FM_SCL;
    fm_wait();
    R32(GPIOF + BRR) = FM_SCL;
    fm_wait();
    return v;
}

static uint32_t __attribute__((noinline)) fm_read(uint32_t reg)
{
    uint32_t v;
    fm_start();
    fm_byte(FM_DEV);
    fm_byte(reg);
    fm_start();                                   /* repeated start */
    fm_byte(FM_DEV | 1u);
    v = fm_rbyte(0) << 8;
    v |= fm_rbyte(1);
    fm_stop();
    return v;
}

/* What the factory start-up routine (0x0800889C) writes after the reset and enable of register 2. */
static const uint16_t fm_init_seq[] = {
    0x05,0x00EF, 0x07,0x0202, 0x12,0x8660, 0x1B,0x8ADE, 0x36,0x7114, 0x39,0x1A16, 0x3B,0x273C,
    0x3C,0x3C41, 0x3D,0x0446, 0x3E,0x1E12, 0x3F,0x1428, 0x43,0x0202
};
#define FM_REG2 0xC069u                                /* 9.7: bit 3 = RDS_EN; 10.4scan: bit 13 (0x2000) = force mono */
#define FM_MONO 0x2000u

/* ---- 9.7: RDS (radio data system) on the FM chip --------------------------------------------
   With RDS_EN (02H bit 3) the chip decodes RDS groups. RDSR (0AH bit 15) says a group is ready
   in 0CH-0FH. Some chips keep RDSR high after a read, so a group counts as new only when the
   blocks change (or RDSR went low in between). Groups 0A/0B carry the 8-character station name
   (PS, each segment seen twice); groups 2A/2B carry up to 64 characters of radio text (RT).
   10.4scan fixes: the status register 0x0B is read before and after the blocks, and the blocks
   are read twice; a group is used only when the status matches and both block reads agree (the
   chip can change them while they are read, which mixed the station name with the song title).
   The programme identifier (block A) locks the text to one station; group E, block B errors and
   a missing version B PI (block C) drop the group. PS and RT are shown only after two complete
   matching passes, so a changed pair or character restarts the check; the last RT stays while
   the next one is built. A 2B text without CR ends at 32 characters. Characters follow the RDS
   basic set G0 (IEC 62106-4 Table 4); accented letters show as their base ASCII letter. */
#define RDS_RT_VIEW 18u
static char rds_ps[9], rds_ps_a[8], rds_rt[65];
static uint8_t rds_rt_n[64];                       /* next RT: low 7 bits = char (0 = end), bit 7 = received */
static uint16_t rds_ra, rds_rb, rds_rc, rds_rd;
static uint16_t rds_scroll, rds_scroll_t, rds_miss;
static uint16_t rds_pi, rds_pi_c;
static uint8_t rds_have, rds_saw_zero, rds_ps_ok, rds_ps_got, rds_ps_wait, rds_rt_ab, rds_rt_len, rds_rt_nend;
static uint8_t rds_rt_wait, rds_rt_2b;
static uint8_t rds_ps_dirty, rds_rt_dirty;
static uint8_t rds_pi_n, rds_pi_ok;
static uint8_t rds_pty, rds_pty_ok;               /* 10.4scan: programme type (block B bits 9:5) */
static uint8_t rds_st, rds_st_dirty;              /* 10.4scan: stereo pilot (10H bit 10) */
static void rds_text_clear(void)
{
    for (uint32_t i = 0; i < 9u; i++)
        rds_ps[i] = 0;
    for (uint32_t i = 0; i < 8u; i++)
        rds_ps_a[i] = 0;
    for (uint32_t i = 0; i < 65u; i++)
        rds_rt[i] = 0;
    for (uint32_t i = 0; i < 64u; i++)
        rds_rt_n[i] = 0;
    rds_ps_ok = rds_ps_got = rds_ps_wait = 0;
    rds_rt_ab = 0xFFu;
    rds_rt_len = 0;
    rds_rt_nend = 0xFFu;
    rds_rt_wait = 0;
    rds_rt_2b = 1;
    rds_scroll = rds_scroll_t = 0;
    rds_pty = rds_pty_ok = 0;
    rds_ps_dirty = rds_rt_dirty = 1;
}
static void rds_reset(void)
{
    rds_text_clear();
    rds_have = 0;
    rds_saw_zero = 1;
    rds_ra = rds_rb = rds_rc = rds_rd = 0;
    rds_pi = rds_pi_c = 0;
    rds_pi_n = rds_pi_ok = 0;
    rds_miss = 0;
    rds_st_dirty = 1;
    rds_st = 0;
}
/* RDS basic character set G0 (IEC 62106-4:2018 Table 4), codes 0x80-0xFF: accented and special
   Latin letters fold to their base ASCII letter. Symbols the font cannot show are spaces; the
   ones with a plain ASCII form use it (superscript 1-3, +/-/+/, micro/u, inverted ?/?, degree/o). */
static const char rds_ext[] =
    "aaeeiioouuNCSs!I" "aaeeiioouuncsgii"
    "aa  Genop  $    " "o123+Inuu?/o    "
    "AAEEIIOOUURCSZDL" "AAEEIIOOUUrcszdl"
    "AAAOyYOOTNRCSZTd" "aaaowyootnrcszt ";
static uint8_t rds_char(uint32_t c)
{
    if (c == 0x5Eu || c == 0x7Eu)
        return '-';
    if (c == 0x24u)
        return ' ';                                /* G0 0x24 is the generic currency sign */
    if (c >= 0x20u && c <= 0x7Au && c != 0x60u)
        return (uint8_t)c;
    if (c >= 0x80u)
        return (uint8_t)rds_ext[c - 0x80u];
    return ' ';
}
static void rds_stale(void)                        /* no valid group for about 10 s: drop the old text */
{
    if ((rds_ps_ok || rds_rt_len || rds_pty_ok) && ++rds_miss >= 600u) {
        rds_miss = 0;
        rds_text_clear();
    }
}
static void rds_ps_pair(uint32_t seg, uint32_t c0, uint32_t c1)
{
    uint32_t at = seg * 2u;
    char p0 = (char)rds_char(c0), p1 = (char)rds_char(c1);
    if (rds_ps_a[at] != p0 || rds_ps_a[at + 1u] != p1) {
        rds_ps_a[at] = p0;
        rds_ps_a[at + 1u] = p1;
        if (rds_ps_wait) {                         /* a changed pair restarts the check */
            rds_ps_got = (uint8_t)(1u << seg);
            rds_ps_wait = 0;
            return;
        }
    }
    rds_ps_got |= (uint8_t)(1u << seg);
    if (rds_ps_got != 0x0Fu)
        return;
    rds_ps_got = 0;
    if (!rds_ps_wait) {                            /* first full pass without a change */
        rds_ps_wait = 1;
        return;
    }
    uint32_t chg = !rds_ps_ok, vis = 0;            /* second matching pass: show the name */
    for (uint32_t i = 0; i < 8u; i++) {
        if (rds_ps[i] != rds_ps_a[i])
            chg = 1;
        rds_ps[i] = rds_ps_a[i];
        if (rds_ps_a[i] != ' ')
            vis = 1;
    }
    rds_ps[8] = 0;
    if (vis) {
        rds_ps_ok = 1;
        if (chg)
            rds_ps_dirty = 1;
    } else if (rds_ps_ok) {
        rds_ps_ok = 0;
        rds_ps_dirty = 1;
    }
}
static void rds_rt_put(uint32_t c, uint32_t at)
{
    uint8_t v = c == 0x0Du ? 0u : rds_char(c);     /* CR ends the text; LF and others become spaces */
    if (rds_rt_nend != 0xFFu && at > rds_rt_nend)
        return;                                    /* positions past the CR are not part of the text */
    if (rds_rt_wait && (rds_rt_n[at] & 0x7Fu) != v) {
        for (uint32_t i = 0; i < 64u; i++)         /* a changed character restarts the check */
            rds_rt_n[i] &= 0x7Fu;
        rds_rt_nend = 0xFFu;
        rds_rt_wait = 0;
    }
    rds_rt_n[at] = (uint8_t)(0x80u | v);
    if (!v && at < rds_rt_nend)
        rds_rt_nend = (uint8_t)at;
}
static void rds_rt_done(void)
{
    /* Every place up to the CR (or 32 for 2B, 64 for 2A) must be in for two matching passes. */
    uint32_t t = rds_rt_nend != 0xFFu ? rds_rt_nend : rds_rt_2b ? 32u : 64u, ok = 1;
    for (uint32_t i = 0; i < t; i++)
        if (!(rds_rt_n[i] & 0x80u)) {
            ok = 0;
            break;
        }
    if (!ok)
        return;
    for (uint32_t i = 0; i < 64u; i++)
        rds_rt_n[i] &= 0x7Fu;                      /* drop the marks, keep the candidate text */
    if (!rds_rt_wait) {                            /* first complete pass */
        rds_rt_wait = 1;
        return;
    }
    uint32_t len = t;
    while (len && rds_rt_n[len - 1u] == ' ')
        len--;
    uint32_t chg = len != rds_rt_len;
    for (uint32_t i = 0; i < len && !chg; i++)
        if ((uint8_t)rds_rt[i] != rds_rt_n[i])
            chg = 1;
    if (chg) {
        for (uint32_t i = 0; i < len; i++)
            rds_rt[i] = (char)rds_rt_n[i];
        rds_rt[len] = 0;
        rds_rt_len = (uint8_t)len;
        rds_rt_dirty = 1;
        rds_scroll = rds_scroll_t = 0;
    }
}
static void rds_poll(void)
{
    uint32_t st = fm_read(0x0Au);
    uint32_t stereo = (st & 0x0400u) ? 1u : 0u;
    if (stereo != rds_st) {                        /* 10.4scan: live stereo / mono indicator */
        rds_st = (uint8_t)stereo;
        rds_st_dirty = 1;
    }
    if (!(st & 0x8000u)) {
        rds_saw_zero = 1;
        rds_stale();
        return;
    }
    uint32_t sb = fm_read(0x0Bu);
    uint32_t a = fm_read(0x0Cu), b = fm_read(0x0Du), c = fm_read(0x0Eu), d = fm_read(0x0Fu);
    if (fm_read(0x0Cu) != a || fm_read(0x0Du) != b || fm_read(0x0Eu) != c || fm_read(0x0Fu) != d ||
        fm_read(0x0Bu) != sb) {
        rds_stale();                               /* the group changed while it was read */
        return;
    }
    uint32_t fresh = !rds_have || rds_saw_zero || a != rds_ra || b != rds_rb || c != rds_rc || d != rds_rd;
    rds_ra = (uint16_t)a;
    rds_rb = (uint16_t)b;
    rds_rc = (uint16_t)c;
    rds_rd = (uint16_t)d;
    rds_have = 1;
    rds_saw_zero = 0;
    if (!fresh || (sb & 0x10u) || ((sb >> 2) & 3u) == 3u || (sb & 3u)) {
        rds_stale();
        return;
    }
    /* The programme identifier (block A) locks the text to one station: 3 equal ones after a
       tune; a different one must come 12 times in a row (about 1 s) before the station changes. */
    if (rds_pi_ok && a == rds_pi) {
        rds_pi_n = 0;
    } else {
        if (rds_pi_c == a)
            rds_pi_n++;
        else {
            rds_pi_c = (uint16_t)a;
            rds_pi_n = 1;
        }
        if (!rds_pi_ok) {
            if (rds_pi_n < 3u) {
                rds_stale();
                return;
            }
            rds_pi_ok = 1;
        } else if (rds_pi_n >= 12u) {
            rds_text_clear();
        } else {
            rds_stale();
            return;
        }
        rds_pi = (uint16_t)a;
        rds_pi_c = (uint16_t)a;
        rds_pi_n = 0;
    }
    uint32_t type = (b >> 12) & 0xFu, ver = (b >> 11) & 1u;
    if (ver && c != a) {                           /* version B repeats the PI in block C */
        rds_stale();
        return;
    }
    rds_miss = 0;
    uint32_t pty = (b >> 5) & 0x1Fu;
    if (!rds_pty_ok || pty != rds_pty) {
        rds_pty = (uint8_t)pty;
        rds_pty_ok = 1;
        rds_ps_dirty = 1;
    }
    if (type == 0u) {
        rds_ps_pair(b & 3u, d >> 8, d & 0xFFu);
    } else if (type == 2u) {
        uint32_t ab = (b >> 4) & 1u, idx = (b & 0xFu) * (ver ? 2u : 4u);
        if (ab != rds_rt_ab) {
            for (uint32_t i = 0; i < 64u; i++)
                rds_rt_n[i] = 0;
            rds_rt_nend = 0xFFu;
            rds_rt_wait = 0;
            rds_rt_2b = 1;
            rds_rt_ab = (uint8_t)ab;
        }
        if (!ver)
            rds_rt_2b = 0;
        uint32_t n = ver ? 2u : 4u;
        for (uint32_t k = 0; k < n; k++) {
            uint32_t ch;
            if (ver)
                ch = k ? d & 0xFFu : d >> 8;
            else
                ch = k == 0u ? c >> 8 : k == 1u ? c & 0xFFu : k == 2u ? d >> 8 : d & 0xFFu;
            uint32_t at = idx + k;
            if (at < 64u)
                rds_rt_put(ch, at);
        }
        rds_rt_done();
    }
}

/* ---- state ---------------------------------------------------------------------------------- */
enum { M_CH, M_VFO, M_FM };
#include "chans.h"
/* The table is read through a pointer the compiler cannot see through, because the loader page may
   have replaced the list in the image. */
static inline const ChTab *chtab(void)
{
    const ChTab *p = &chtab_;
    __asm__ volatile("" : "+r"(p));
    return p;
}
/* 8.4: a list longer than the build holds lives in the memory chip at CHX_BASE: a 16-byte head ("CHXB",
   count, 8 spare) then the channels, 28 bytes each, as in the build's table. When the chip holds a list it
   replaces the build's one. The radio keeps, in the memory past its 4 KB of variables (free unless an update
   is running), a 16-bit key of each channel's frequency (for "which channel is this frequency") and four
   blocks of 16 channels read from the chip; CH(i) hands back channel i from the build or from a block. */
#define CHX_BASE 0x1F0000u
#define CHX_END 0x1F8000u                              /* the channel list may use the chip up to here */
#define CHX_MAX 1000u
#define CHX_KEY ((volatile uint16_t *)0x20002000u)    /* 2000 bytes */
#define CHX_BLK ((Chan *)0x20002800u)                 /* 4 x 16 x 28 = 1792 bytes */
#define CHX_TAG ((volatile uint16_t *)0x20002F00u)    /* block held in each slot, plus one; [4] = next slot to reuse */
static uint16_t chx_n;
static const Chan *chp(uint32_t i);
static void chx_init(void);
static uint32_t xf_wake(void);
static void hw_release(void);
#define CH(i) (*chp(i))
/* Repeaters with their positions (7.2), for "the nearest repeaters": frequency and shift in 10 Hz, position
   in 1/10000 minute of arc (south and west negative), CTCSS tone number (0 = none), call sign. The build
   holds none: the flash page finds the table by its first word ("RPTB") and writes in the list the user
   picks there (a coordinator's CSV with latitude and longitude), like the channel list. */
typedef struct { uint32_t f; int32_t shift, lat, lon; uint8_t tone, flags; char name[6]; } Rptr;
/* 8.5: the list lives in the memory chip (RPX_BASE: "RPXB", count, then the records sorted by frequency),
   sent from wavexradio.com like the channel list. */
#define RPX_BASE 0x1B0000u
#define RPX_MAX 4000u
#define SAX_BASE 0x1A8000u                         /* satellites and passes ("SAXB") */
#define STU_BASE 0x1A6000u                         /* Studio: colours, sounds, texts, keys ("WXST") */
#define PIC_BASE 0x180000u                         /* the boot picture: 240 x 320, two bytes a dot, as the screen takes them */
#define XB ((uint8_t *)0x20003240u)                /* small buffers in the spare memory for records read from the chip */
/* 10.4scan: broadcast FM stations sent from My Radio. A 16-byte head ("FMXB", count as a 32-bit little-endian
   number, 8 spare) then 16-byte records: frequency in 100 kHz steps (16-bit, 875-1080 = 87.5-108.0 MHz),
   flags (bit 0 = force mono), 1 spare, 12-byte name (printable ASCII, zero padded). At start the list is
   read into RAM at start (64 records = 1024 bytes in the variables region; the pager build keeps its state in
   the spare memory above the link and update buffers). */
#define FMX_BASE 0x1C8000u
#define FMX_MAX 64u
#define FMX_NAME 12u
typedef struct { uint16_t f; uint8_t flags, spare; char name[FMX_NAME]; } Fmx;
static Fmx fmx[FMX_MAX];
static uint16_t fmx_n;
static uint32_t fmx_find(uint32_t f)                /* saved FM station on f, plus one; 0 if none */
{
    for (uint32_t i = 0; i < fmx_n; i++)
        if (fmx[i].f == f)
            return i + 1u;
    return 0;
}
static uint32_t fmx_name(char *out, uint32_t n)     /* name of saved station n (1-based), cleaned and trimmed */
{
    const Fmx *r = &fmx[n - 1u];
    uint32_t k = 0;
    while (k < FMX_NAME) {
        uint8_t c = (uint8_t)r->name[k];
        if (!c)
            break;
        out[k++] = c >= 0x20u && c <= 0x7Eu ? (char)c : ' ';
    }
    while (k && out[k - 1u] == ' ')
        k--;
    out[k] = 0;
    return k;
}
static uint16_t rp_n;
static uint16_t st_np;
static uint8_t ch_mp;                               /* 8.5: the tuned channel's own power (bits 0-1: 1 low, 2 mid, 3 high) and receive mode (bits 2-4, as rxm) */
#define RXM (ch_mp >> 2 ? (uint32_t)(ch_mp >> 2) : rxm)
static void bank_step(void);
static uint32_t bank_cname(char *out, uint32_t b);
static uint32_t bank_num(char *out, uint32_t b);
static void bank_strip(uint32_t x0, uint32_t aw, uint32_t y);
static void side_act(uint32_t a);
static void cm_open(void);
static void cm_key(uint32_t k);
static void fsv_open(void);
static uint32_t cp_due;
static uint8_t knob_banks;                        /* Home memory mode: knob selects scan banks. */
static uint32_t ck_t;                             /* half-ms clock timer: clock app, multi-tap typing */
static uint8_t st_ns;
static uint8_t stu_fl, stu_nj, stu_nc, stu_key[4];
static void xf_read(uint32_t addr, uint8_t *to, uint32_t n);
static void *xr(uint32_t addr, uint32_t n, uint32_t slot)   /* n bytes of the chip at addr; buffer 0 to 3, 40 bytes each */
{
    uint8_t *b = XB + slot * 40u;
    uint32_t woke = xf_wake();
    xf_read(addr, b, n);
    if (woke)
        hw_release();
    return b;
}
#define RP_R(i) ((const Rptr *)xr(RPX_BASE + 16u + (i) * 24u, 24, 0))
#define RP_N ((uint32_t)rp_n)
#define FW_VER "10.4"
#define FW_TAG "scan6"                             /* wavex_scanner: receive-only scanner build; 4VFO in Channels */
static uint32_t ch_hide(uint32_t i);
static void pal_load(void);
static uint16_t crc16x(const uint8_t *p, uint32_t n);
#define NCHAN (chx_n ? (uint32_t)chx_n : chtab()->n > CH_MAX ? CH_MAX : chtab()->n)
static const uint16_t steps[] = { 500, 625, 1250, 2500, 10000 };  /* 5, 6.25, 12.5, 25, 100 kHz in 10 Hz units */
static const char step_name[5][9] = { "5 kHz", "6.25 kHz", "12.5 kHz", "25 kHz", "100 kHz" };
#define NSTEPS 5u

#if WX_PAGER
static uint32_t pager_active;
#else
#define pager_active 0u
#endif
static uint32_t mode, freq, ch, fm, sql, mon, rxm, step_i, scanning, is_open, rssi;
static uint8_t ent_lead;                           /* 8.5: the first digit typed (FM: 8 or 9 = three digits) */
static uint32_t entry, nentry, hi, lo, scan_hold, scan_wait, meter_segs, meter_bars;
static uint8_t scan_car;                           /* 9.0: this channel's wait for a carrier has been given */
static uint8_t scan_sig;                           /* 10.4scan: the scan holds a signal the readout shows */
static uint8_t scan_shown;                         /* 10.3s: the SCANNING tile is on the home screen */
static uint8_t scan_mtr;                           /* 10.4scan: meter repaint divider while hopping */
/* 9.1: the scan runs on its own tick (about 8 ms a look), so that a hop costs a look, not four.
   sc_ok: the channels this scan may stop on, one bit each, built once when the scan starts, so a
   hop does not read channel records, skip flags and the scan group of every channel it passes. */
#define SC_MAX 1000u
static uint8_t sc_ok[(SC_MAX + 7u) / 8u];
static uint32_t vrx, tsq, tone_lost, menu_top;     /* VFO receive code (vrx, 7.5e): 0 none, 1-50 CTCSS, 51-154 DCS;
                                                      tsq: channels listen for their own code */
static uint32_t sq_note;
static uint32_t tick_seed, up_s, prio, scan_n, scan_back, trip;
/* 10.4scan: scan diagnostic. scan_hops counts scan_tune() hops; mlp_step() samples the main-loop pass
   period and hop rate over about a second with the half-ms clock timer. */
static uint32_t scan_hops, mlp_n, mlp_t, mlp_h, mlp_p, mlp_hps10, mlp_pcs, mlp_ok;
/* Screen light: goes off after a while without a key, to save the battery. bl_i: 0 = 30 s, 1 = 60 s,
   2 = always on, 3 = 15 s, 4 = 5 s, 5 = 10 s. Five seconds before it goes off it dims to 10 percent.
   The first key press in the dark only brings the light back. */
static uint32_t bl_i, bl_idle, bl_dark, bl_swallow;
static uint8_t bl_dim, bl_redraw;
/* 8.5e: Settings > Brightness, its own page: 5 to 100 % in 5 % steps (knob, Up/Down, P1/P2). 100 % = the light
   pin simply on, as before; below that timer 14 channel 1 drives PA4 (alternate function 4) as a 1000-step pulse
   train of about 12-24 kHz. bri (percent) is kept in the offsets page, BRI_WORD. */
#define BRI_WORD 231u
#define TIM14_BASE 0x40002000u
static uint8_t bri, boot_ask;                  /* bri: percent, 0 = never set = 100 */
#define BRI_PCT ((uint32_t)(bri ? bri : 100u))
static uint32_t xw_erase(uint32_t a);
static void bri_open(void);
static void bri_key(uint32_t k);
static void moff_key(uint32_t k);
static void pal_load(void);
static void hw_release(void);
/* 8.5e: My position, typed in the GPS app (P2) or taken from a fix there: used when there is no GPS fix
   (nearest repeaters). In 1/10000 minute of arc like g_lati; kept in the offsets page from
   POS_WORD (four words: latitude + 54000000, longitude + 108000000, high half first; 0xFFFF = none). */
#define POS_WORD 232u
#define LOCK_WORD 236u                             /* 8.5e (#21): 1 = keys locked */
#define BANK_WORD 259u                             /* 10.4scan: 15-bit mask of scan banks chosen */
#define BANK_NAME_WORD 260u                        /* 10.4scan: 15 bank names, 8 characters each, 4 words a bank */
static void of_put(uint32_t i, uint32_t v);
static void of_write(const uint32_t *idx, const uint32_t *val, uint32_t n);
static int32_t pos_lat, pos_lon;
static uint8_t pos_man;
static void bl_level(uint32_t pct)
{
    if (pct >= 100u || pct < 5u) {
        R32(TIM14_BASE + 0x00) = 0;
        R32(GPIOA + 0x00) = (R32(GPIOA + 0x00) & ~(3u << 8)) | (1u << 8);     /* PA4: a plain output, high */
        R32(GPIOA + BSRR) = LCD_BL;
        return;
    }
    R32(TIM14_BASE + 0x00) = 0;                    /* stop first, so a change of duty cannot glitch */
    R32(0x4002101Cu) |= 1u << 8;                  /* timer 14 clock */
    R32(TIM14_BASE + 0x28) = 0;                    /* v8: no prescaler: 4x faster, out of the voice band */
    R32(TIM14_BASE + 0x2C) = 999;
    R32(TIM14_BASE + 0x18) = 0x68;                 /* channel 1: pulse width mode 1, buffered */
    R32(TIM14_BASE + 0x34) = pct * 10u;
    R32(TIM14_BASE + 0x20) = 1;                    /* channel 1 output on */
    R32(TIM14_BASE + 0x14) = 1;
    R32(TIM14_BASE + 0x00) = 0x81;
    R32(GPIOA + 0x20) = (R32(GPIOA + 0x20) & ~(0xFu << 16)) | (4u << 16);  /* PA4: alternate function 4 */
    R32(GPIOA + 0x00) = (R32(GPIOA + 0x00) & ~(3u << 8)) | (2u << 8);
}
static void bl_on(void)
{
    bl_level(BRI_PCT);
}
static void bl_dim_on(void)                        /* 10 percent, or the user's own level if lower */
{
    bl_level(BRI_PCT < 10u ? BRI_PCT : 10u);
}
static void bl_off(void)
{
    R32(GPIOA + 0x00) = (R32(GPIOA + 0x00) & ~(3u << 8)) | (1u << 8);     /* PA4 a plain output first, then low */
    R32(GPIOA + BRR) = LCD_BL;
    R32(TIM14_BASE + 0x00) = 0;
}
static void bl_wake(void)
{
    bl_idle = 0;
    if (bl_dark) {
        bl_dark = 0;
        bl_dim = 0;
        bl_on();
        bl_redraw = 1;                             /* a changing screen is painted once when the light returns */
    } else if (bl_dim) {
        bl_dim = 0;
        bl_on();
    }
}
static struct { uint32_t f, t; uint16_t level; } act[8];
static uint32_t before_fm, in_menu, menu_i, theme, ab;
#define DISP_2VFO 0u
#define DISP_1VFO 1u
#define DISP_4VFO 2u
static struct {
    uint8_t active : 2;
    uint8_t watch : 1;
    uint8_t disp : 2;
    uint8_t next : 2;
    uint8_t quiet : 1;
} v4s;
#define disp_mode (v4s.disp)
#define v4_watch (v4s.watch)
#define v4_active (v4s.active)
#define w4_next (v4s.next)
#define v4_quiet (v4s.quiet)
static uint32_t vfo1;                              /* Settings > Display: 2VFO, 1VFO or 4VFO; vfo1 mirrors 1VFO */
static uint32_t v4_f[4];
static uint32_t v4_okf(uint32_t f);
/* 7.1 */
static uint32_t saver_lv, ps_idle, ps_t0;          /* battery saver level (0 Off, 1 Light, 2 Normal, 3 Deep): see ps_step() */
static uint8_t ps_sleep, ps_win, ps_skip, ps_alt, ps_watch_look;   /* nap left, window looks left, skip, next wake side/slot, saver watch look */
#define BANK_N 15u
#define BANK_MASK ((1u << BANK_N) - 1u)
#define BANK_NLEN 8u
static uint32_t bank_sel;                          /* scan banks selected for scan: bit 0 = bank 1; 0 = all channels */
static uint32_t scan_grp, scan_delay, scan_resume, scan_fast, klock, rev;   /* scan group, delay s (0-5), resume (0 Normal, 1 Carrier, 2 Time), speed (0 Normal, 1 Fast), keys locked, reverse */
static uint8_t am_on;                              /* the factory's AM set-up is in force */
/* 8.4c: two radio chips. chip_id19 = register 0 read 4819 (the FD6818); cp4819 = this radio is run with that
   chip's own set-up (see rf_start). chip_set is Settings > Chip, which only a radio whose chip reads 4819 can
   change: 0 Auto (its own set-up), 1 the 4829 set-up as up to 8.4. A chip that reads 4829 always gets the 4829
   set-up. rf_band: the band word last written (0xFF: none). chip_set is kept in the offsets page, CHIP_WORD. */
static uint8_t cp4819, chip_set, chip_id19, rf_band;
#define CHIP_WORD 226u                             /* 1 = the set-up of 8.4 on a 4819 radio; anything else = Auto */
static uint8_t vo_dot;                             /* VOR: the shortest tone heard, in 10 ms (0 = 100 ms) */
static uint8_t usb_on, vo_code, vo_n, aud_lv, dmr_n, dmr_k;
static struct {
    uint8_t wf_row : 6;
    uint8_t dmr_on : 1;
    uint8_t vo_st : 1;
} bits8;
#define wf_row (bits8.wf_row)
#define dmr_on (bits8.dmr_on)
#define vo_st (bits8.vo_st)
static uint16_t dmr_last;                   /* aud_lv: Settings > Audio, 0 Normal 1 Low 2 High (8.0h) */  /* USB set-up in force; VOR ident decoder (8.0h) */
static char vo_txt[8];
static uint32_t sq_fac, sq_op;                     /* Settings > Sq: 1 = the factory's squelch; its "open" reading here */
static uint32_t wx_f, wx_best, wx_at, wx_last, wx_tf;
static uint8_t wx_on, wx_ph, wx_n, wx_hits, wx_alarm;   /* weather alert: see wx_step() */
static struct { uint32_t mode, ch, freq; } wx_back;
/* 7.2: the repeater the VFO is on (from the list): its shift, tone and call apply while freq == rp_f */
static uint32_t rp_f, rp_tone, rp_i, rp_band, rp_seen, rp_has, rp_cnt, rp_fixed;
static int32_t rp_shift, rp_lat, rp_lon;
static char rp_name[7];
static void ps_kick(void);
static void wx_restore(void);
/* 8.4c: the chip does not put a 1 on the data line for the first bit of an answer: the line keeps what the address
   left on it, so the top bit of every even register read 0 (0x30 came back 3FF1 for BFF1, and the counter's low
   word in 0x0E was 327.68 kHz short whenever that bit was set: 146.520 showed as 146.192). The factory's read
   routine (0x0800F3A0) pulls the line up while it listens. So does this one, for the readings that are shown:
   the counter and the Registers page. Everything else reads as before. */
static uint32_t rf_read_up(uint32_t reg)
{
    uint32_t v;
    R32(GPIOC + PUPDR) = (R32(GPIOC + PUPDR) & ~(3u << 28)) | (1u << 28);
    v = rf_read(reg);
    R32(GPIOC + PUPDR) &= ~(3u << 28);
    return v;
}
/* Repeater offsets typed on the radio: one half-word per channel (0..199) and two for the VFO (200 below
   300 MHz, 201 above: a +5 MHz typed on 70 cm must not follow the VFO to 2 m), in kHz
   + 0x8000; 0xFFFF = none typed (a channel then keeps the shift from the channel list, the VFO has none).
   Kept in their own flash page (0x0801F400): past the largest program the loader or an update writes
   (0x0801F000), before the waypoint and settings pages. */
#define OF_PAGE 0x0801F400u
#define OF_VFO  200u
#define OF_MAGIC 0x4F46u                           /* in the page's last half-word once it is ours */
static int32_t of_get(uint32_t i, int32_t dflt)    /* in 10 Hz, like the channel table's shift */
{
    uint32_t v = i < OF_VFO + 2u ? *(volatile const uint16_t *)(OF_PAGE + 2u * i) : 0xFFFFu;
    if (*(volatile const uint16_t *)(OF_PAGE + 1022u) != OF_MAGIC || v == 0xFFFFu)
        return dflt;
    return ((int32_t)v - 0x8000) * 100;
}
static int32_t ch_shift(uint32_t i)
{
    return i < OF_VFO ? of_get(i, CH(i).shift) : CH(i).shift;   /* 8.4: typed offsets for the first 200 only */
}
/* Channels a scan leaves out, marked on the radio (Back during a scan): one bit a channel in the same page,
   half-words 208-220, 0 = leave out, so a fresh page leaves none out. Settings > Skips clears them. */
#define SK_WORD 208u
static uint32_t cid, t_mdc, t_neg;                 /* Caller ID (MDC1200 receive) */
static uint8_t wide_rx;
static uint32_t sk_get(uint32_t i)
{
    volatile const uint16_t *pg = (volatile const uint16_t *)OF_PAGE;
    return i < 208u && pg[511] == OF_MAGIC && !((pg[SK_WORD + (i >> 4)] >> (i & 15u)) & 1u);
}
/* 10.4scan: temporary lockout (P1 during a channel scan). One bit a channel in RAM, cleared by start.S, so
   it lasts until power off; Settings > Skips clears it too. 125 bytes covers all SC_MAX channels. */
static uint8_t tskip[(SC_MAX + 7u) / 8u];
static uint32_t tsk_get(uint32_t i)
{
    return i < SC_MAX && ((tskip[i >> 3] >> (i & 7u)) & 1u);
}
static void tsk_set(uint32_t i)
{
    if (i < SC_MAX)
        tskip[i >> 3] |= (uint8_t)(1u << (i & 7u));
}
static void tsk_clear(void)
{
    for (uint32_t k = 0; k < sizeof tskip; k++)
        tskip[k] = 0;
}
/* Automatic repeater offset for the VFO (when none was typed): the usual 2 m pairs, and 70 cm repeaters
   on 440-445 MHz with inputs 5 MHz up. In 10 kHz units. */
static int32_t ars(uint32_t f)
{
    static const uint16_t band[6][2] = { { 14510, 14550 }, { 14600, 14640 }, { 14660, 14700 },
                                         { 14700, 14740 }, { 14760, 14800 }, { 44000, 44500 } };
    static const int32_t sh[6] = { -60000, 60000, -60000, 60000, -60000, 500000 };
    uint32_t r, k = udiv(f, 1000, &r);
    for (uint32_t i = 0; i < 6u; i++)
        if (k >= band[i][0] && k < band[i][1])
            return sh[i];
    return 0;
}
static int32_t vfo_shift(void)
{
    if (rp_f && rp_f == freq)                      /* on a repeater of the list: its own shift */
        return rp_shift;
    return of_get(OF_VFO + (freq >= 30000000u), ars(freq));
}
static void of_fmt(char *b, int32_t s)             /* "+0.600", "-5.000", "+12.500", "+290.015" (MHz) or "Off": b holds 9 + 1 */
{
    uint32_t r, a = (uint32_t)(s < 0 ? -s : s), m, k;
    if (!a) {
        b[0] = 'O'; b[1] = 'f'; b[2] = 'f'; b[3] = 0;
        return;
    }
    m = udiv(a, 100000, &r);
    k = udiv(r, 100, &r);
    *b++ = s < 0 ? '-' : '+';
    if (m >= 100u) {                               /* cross-band splits: 2 m out, 70 cm in is +290 MHz (PR #40) */
        *b++ = (char)('0' + udiv(m, 100, &m));
        *b++ = (char)('0' + udiv(m, 10, &m));
    } else if (m >= 10u)
        *b++ = (char)('0' + udiv(m, 10, &m));
    *b++ = (char)('0' + m);
    *b++ = '.';
    *b++ = (char)('0' + udiv(k, 100, &k));
    *b++ = (char)('0' + udiv(k, 10, &k));
    *b++ = (char)('0' + k);
    *b = 0;
}
static uint32_t dual, dw_phase, dw_cnt, dw_hit, dw_hold;   /* dual watch: see listen() */
#define w4_phase dw_phase
#define w4_cnt dw_cnt
#define w4_hit dw_hit
#define w4_hold dw_hold
static uint32_t v4_ctx(void)     /* 4VFO grid in use: VFO mode, or Channels with 4VFO (not while scanning or in a weather alarm) */
{
    return disp_mode == DISP_4VFO && (mode == M_VFO || (mode == M_CH && !scanning && !wx_alarm));
}
static uint32_t rx_channel(void) /* the selected channel and its own receive set-up are in use */
{
    return mode == M_CH && !v4_ctx();
}
static uint32_t home4(void)
{
    return v4_ctx() && !in_menu && !scanning && !wx_alarm;
}
static uint32_t gps_keep, gps_on, tz12;                    /* GPS on all the time; running now; time zone + 12 hours */
/* 8.5e (#17): 27-31 are the half-hour zones: Newfoundland (-3:30, with daylight time), +3:30, +4:30, +5:30, +9:30.
   tz_min(): the zone + 12 hours, in minutes. */
static uint32_t tz_min(void)
{
    static const uint16_t half[5] = { 510, 930, 990, 1050, 1290 };
    return tz12 > 26u ? half[tz12 - 27u] : tz12 * 60u;
}
static void gps_start(void);
static void gps_stop(void);
static struct { uint32_t mode, ch, freq; } other;   /* the side (A or B) that is not in use; ch selects all of that channel's settings */
static const uint16_t themes[] = { 0x2EB7, 0x262B, 0xFE62, 0xF7BE, 0x3C1E };
#define THEME_AU_LIGHT 6u
#define NTHEME 7u                /* 8.5: a sixth, "Studio", when wavexradio.com/studio sent one */

static uint8_t cal_dcs;                            /* 9.0: this radio's own factory DCS level (memory chip 0xF212; 0 = none) */
static uint8_t beep_m, dcs_inv;                    /* Settings > Beep (bit 0: keys); Settings > DCS: 1 = inverted polarity */
#define BEEP_WORD 238u
#define SQT_WORD 240u                              /* 9.0: 1 = this radio has had its start on the Factory squelch */
#define SMTR_WORD 241u                             /* 9.6: Settings > S-meter offset, dB + 1 (0xFFFF = 42 dB) */
#define DCSI_WORD 239u
#define SND_WORD  230u                             /* 8.5a: Settings > Sound, 1 = Classic, 2 = Clear (else by chip) */
static uint8_t snd_pref;                           /* 8.5b: Settings > Sound as chosen: 0 not chosen, 1 Classic, 2 Clear */
#define snd_wx (snd_pref ? snd_pref == 1u : cp4819 != 0u)   /* 1 = Classic. Not chosen: Clear on a 4829, Classic on a 4819 */
static void *xr(uint32_t addr, uint32_t n, uint32_t slot);
static uint32_t xf_dead;

/* The frequency of the repeater input (the channel's shift, or the VFO offset, applied). Reverse (hold Back
   on the home screen) listens there: to hear the other station direct on a repeater's output. Any change of
   channel or frequency ends it. */
static uint32_t shifted(void)
{
    return rx_channel() ? freq + (uint32_t)ch_shift(ch) : (mode == M_VFO || v4_ctx()) ? freq + (uint32_t)vfo_shift() : freq;
}
static uint32_t rxf(void)                          /* the frequency really listened on */
{
    return rev && mode != M_FM ? shifted() : freq;
}

static uint32_t is_am(void)
{
    return RXM == 3u || (RXM == 0u && ((freq >= 10800000u && freq < 13700000u) || (freq >= 22500000u && freq < 40000000u)));   /* Auto: AM in the air band and the military air band */
}

/* The CTCSS tone in use: the channel's own in channel mode, the chosen receive tone in VFO. 0 = none.
   The VFO's choice (vrx): 1-50 a CTCSS tone, 51-154 a DCS code from the table below (7.4). */
static uint32_t chan_tone(void)
{
    return rx_channel() ? (CH(ch).tone <= 50u ? CH(ch).tone : 0u)
         : (mode == M_VFO || v4_ctx()) ? (rp_f && rp_f == freq && rp_tone ? rp_tone : (vrx <= 50u ? vrx : 0u)) : 0u;
}
static uint32_t chan_dcs(void);
#define NDCS 104u
static const uint16_t dcs_codes[NDCS] = {          /* the 104 standard DCS codes, written in octal */
    0023, 0025, 0026, 0031, 0032, 0036, 0043, 0047, 0051, 0053, 0054, 0065, 0071, 0072, 0073, 0074,
    0114, 0115, 0116, 0122, 0125, 0131, 0132, 0134, 0143, 0145, 0152, 0155, 0156, 0162, 0165, 0172,
    0174, 0205, 0212, 0223, 0225, 0226, 0243, 0244, 0245, 0246, 0251, 0252, 0255, 0261, 0263, 0265,
    0266, 0271, 0274, 0306, 0311, 0315, 0325, 0331, 0332, 0343, 0346, 0351, 0356, 0364, 0365, 0371,
    0411, 0412, 0413, 0423, 0431, 0432, 0445, 0446, 0452, 0454, 0455, 0462, 0464, 0465, 0466, 0503,
    0506, 0516, 0523, 0526, 0532, 0546, 0565, 0606, 0612, 0624, 0627, 0631, 0632, 0654, 0662, 0664,
    0703, 0712, 0723, 0731, 0732, 0734, 0743, 0754
};
/* The DCS code in use (its octal digits as a number, e.g. 023 = 0x13): the channel's own, or the VFO's.
   0 = none. A repeater of the REPEAT list with a CTCSS tone overrides the VFO's choice, as for tones. */
#define CH_XT  8u                                  /* 9.0: the channel says what it receives (else Ch squelch decides) */
#define CH_RXD 16u                                 /* 9.0: ... it receives on its DCS code (else the CTCSS tone in dcs bits 9-14) */
static uint32_t chan_dcs(void)
{
    if (rx_channel())                              /* 9.0: a channel that receives on a code */
        return (CH(ch).flags & (CH_XT | CH_DCS)) == CH_XT ? 0u : CH(ch).dcs & 0x1FFu;
    if ((mode == M_VFO || v4_ctx()) && vrx > 50u && vrx <= 50u + NDCS && !(rp_f && rp_f == freq && rp_tone))
        return dcs_codes[vrx - 51u];
    return 0;
}
/* What the squelch listens for (7.5e): in VFO the receive code of Settings > CTCSS / DCS; a channel listens
   for its own code when Settings > CTCSS > Ch squelch is on. */
static uint32_t rx_tone(void)
{
    if (rx_channel()) {
        uint32_t fl = CH(ch).flags, t = (CH(ch).dcs >> 9) & 63u;
        if (fl & CH_XT)                            /* 9.0: its own receive tone (CHIRP TSQL / Cross), or none */
            return fl & CH_RXD || t > 50u ? 0u : t;
        return tsq ? chan_tone() : 0;
    }
    return (mode == M_VFO || v4_ctx()) && vrx && vrx <= 50u ? vrx : 0;
}
static uint32_t rx_dcs(void)
{
    if (rx_channel()) {
        uint32_t fl = CH(ch).flags;
        return (fl & CH_XT ? fl & CH_RXD : tsq) ? CH(ch).dcs & 0x1FFu : 0u;
    }
    return (mode == M_VFO || v4_ctx()) && vrx > 50u && vrx <= 50u + NDCS ? dcs_codes[vrx - 51u] : 0;
}
/* The chip's sub-audible code registers for a DCS code, as the factory routine 0x08002358 writes them for
   transmit and for receive alike: 0x51 = CDCSS on (0xA000) with the factory's level, 0x07 = the 134.4 bit/s
   rate, then the 23-bit Golay word in two halves into 0x08 (bit 15 picks the half). */
#define CH_INV 32u                                 /* 9.0: the channel sends its DCS code inverted (CHIRP polarity R) */
#define CH_RINV 64u                                /* 9.0c: ... and listens for it inverted (the polarity's second letter) */
static uint32_t dcs_pol(uint32_t fl)               /* 1: inverted. Settings > DCS (*) turns every code over */
{
    return dcs_inv ^ (rx_channel() && (CH(ch).flags & fl) ? 1u : 0u);
}
static void dcs_regs(uint32_t code, uint32_t inv)
{
    uint32_t data = 0x800u | code, g = data << 11;
    uint32_t neg = (chip_id19 ? 0u : 1u) ^ inv;
    for (int32_t i = 11; i >= 0; i--)
        if (g & (1u << (i + 11)))
            g ^= 0xC75u << i;
    /* 9.0 (#70, #44): exactly what the factory's own DCS routine (0x08003F40) writes, for receive and transmit alike:
       0x51 first = code on (bit 15), automatic bandwidth on (bits 9 and 8 clear), this radio's own level, and bit 13
       SET for a normal code on the 4829 (the factory clears it for its inverted "I" codes); on a 4819 the bit means
       the opposite, as in the UV-K5 (8033). Up to 8.6 transmit wrote 8333: automatic bandwidth off, and bit 13
       clear, which a 4829 sends as the inverted code. */
    rf_write(0x51, 0x8000u | (neg << 13) | (cal_dcs ? cal_dcs : 0x33u));
    rf_write(0x07, 0x0AD7);
    rf_write(0x08, data);
    rf_write(0x08, 0x8000u | (g & 0x7FFu));
}

/* Auto tone: while a signal is heard, the chip's measure of its sub-tone (register 0x68: bit 15 clear =
   found, low 13 bits = Hz x 20.65) is matched to the 50 standard tones; three equal looks in a row and it
   is kept for that frequency. The screen shows it when the channel or VFO has no tone of its own. */
static uint32_t at_tone, at_f, at_last, at_hits, at_tick, ad_code, ad_f, ad_last, ad_hits, at_off;   /* at_off (8.0): auto tone / DCS off */
static uint32_t disp_tone(void)
{
    uint32_t t = chan_tone();
    if (!t && at_tone && at_f == freq && mode != M_FM && !chan_dcs())
        t = at_tone;
    return t;
}

/* The audio path is the same for FM and the air band's AM, as in the factory program (its table at 0x0801658A
   has no AM entry); what makes AM there is in rf_tune(). Up to 7.0 this wrote 0x6742 for AM, a guess from
   another radio's chip notes: that way is kept for Settings > Receive > AM, so the two can be compared on
   the radio (Auto in the air band = the factory's way). */
static void rf_audio(uint32_t on)
{
    uint32_t af = !on ? 0u : cp4819 && is_am() ? 7u : RXM == 4u ? 5u : 1u;   /* 4819: AM by the audio type alone; 9.0: a 4829
                                                      always the factory's AM set-up (rf_tune), also when AM is chosen */
    rf_write(0x47, (cp4819 && (snd_wx || is_am()) ? 0x6040u : 0x6042u) | (af << 8));   /* 8.5b: Clear on a 4819: the DM-32's 6042 */
}

static void squelch(uint32_t open)
{
    is_open = open;
    if (open) {
        bl_wake();                                 /* 8.5e: the light comes on with a signal (idea: Z24Guyi) */
        R32(GPIOC + BSRR) = LAMP;
        rf_audio(1);
        R32(GPIOC + BSRR) = SPK;
    } else {
        R32(GPIOC + BRR) = SPK;
        rf_audio(0);
        R32(GPIOC + BRR) = LAMP;
    }
}

/* ---- squelch: two kinds (Settings > Sq) -----------------------------------------------------------
   CLASSIC (as up to 7.0, the default): the signal reading (register 0x67) against 78 + 12 x level, the same
   on every band; open after 2 looks, closed after 6 looks 8 below.
   FACTORY (7.3): the radio chip decides, exactly as in the factory program. Its test (routine 0x0800E1C8) is
   just "register 0x0C bit 1", counted 5 times in a row to open (0x0800E662) and 10 times without to close
   (0x0800E8DC). The chip weighs the reading against register 0x78 (open << 8 | close) AND how noisy the
   demodulated audio is (registers 0x4F, 0x4D, 0x4E), so wide-band noise that reads strong does not open
   it. Thresholds: 0x73 + level minus a correction per band from the radio's calibration (the routine
   0x0800F4D0, swept in the emulator with this radio's calibration: cal/rxcap.py); below 130 MHz and on
   180-200 MHz 0x72 / 0x6F at any level. Levels 1-9 are the factory's own 1-9.
   Why: owners report the factory radio quiet at level 1-2 on every frequency while Classic needs 3 on one
   and 7 on another, and its meter shows noise all the time (2026-12-03). Noise reads strong on some bands;
   only the chip's noise test tells it from a signal.
   7.1 also used the chip's decision but added "or the reading alone is 6 dB over the threshold": that
   second door opens on exactly such noise, the likely reason 7.1 was worse on the radio. No such door here. */
#define SQ_TH (78u + sql * 12u)
static uint32_t sq_fth(uint32_t f, uint32_t *r4f, uint32_t *cl)    /* factory "open" reading for f at the level set */
{
    static const struct { uint16_t below; uint8_t corr, nz; } t[] = {      /* MHz, correction (255: fixed), noise set */
        { 130, 255, 0 }, { 150, 10, 1 }, { 155, 8, 1 }, { 165, 6, 1 }, { 170, 4, 1 }, { 180, 2, 1 }, { 200, 255, 0 },
        { 225, 8, 1 }, { 230, 10, 1 }, { 245, 12, 1 }, { 250, 16, 1 }, { 255, 18, 1 }, { 265, 20, 1 }, { 300, 0, 1 },
        { 350, 0, 0 }, { 355, 37, 0 }, { 360, 36, 0 }, { 365, 35, 0 }, { 400, 34, 0 }, { 450, 30, 2 }, { 460, 28, 2 },
        { 470, 26, 2 }, { 0xFFFF, 25, 2 }
    };
    uint32_t r, mhz = udiv(f, 100000, &r), i = 0;
    while (mhz >= t[i].below)
        i++;
    if (cl)
        *cl = t[i].corr == 255u ? 3u : 1u;         /* how far below "open" the chip's "close" sits */
    if (r4f)
        *r4f = t[i].nz == 0 ? 0x2F2Eu : t[i].nz == 1u ? 0x2827u : 0x2928u;
    return t[i].corr == 255u ? 0x72u : 0x73u + (sql ? sql : 1u) - t[i].corr;
}
/* 10.4scan: remember the last 0x78 / 0x4F pair. rf_hop already relies on these registers keeping their
   values across retunes, so a full tune with the same pair can skip the bus writes. rf_start clears this
   after a chip start. */
static uint16_t sq_w78, sq_w4f;                    /* last 0x78 / 0x4F words written */
static uint8_t sq_wok;                             /* 0 after a chip start: the two words are not there yet */
static void sq_set(uint32_t f)                     /* the chip's squelch registers for f */
{
    uint32_t r4f = 0x2F2Eu, d = 0, w78, w4f;
    if (!sq_fac) {                                 /* Classic: the chip's own squelch is not used; as up to 7.2 */
        w78 = 0x5046;
        w4f = 0x2F2E;
    } else {
        sq_op = sq_fth(f, &r4f, &d);
        w78 = (sq_op << 8) | (sq_op - d);
        w4f = cp4819 ? 0x302Fu : r4f;              /* 8.4c: the 4819 keeps the noise word of its own start-up list */
    }
    if (sq_wok && sq_w78 == w78 && sq_w4f == w4f)  /* nothing changed: a faster scan hop writes nothing */
        return;
    rf_write(0x78, w78);
    rf_write(0x4F, w4f);
    sq_w78 = (uint16_t)w78;
    sq_w4f = (uint16_t)w4f;
    sq_wok = 1;
}
static uint32_t sq_seen(uint32_t r)                /* one look: a signal? r = the reading just taken */
{
    return sq_fac ? (rf_read(0x0C) >> 1) & 1u : r >= SQ_TH;
}
static uint32_t sq_look(uint32_t f)                /* by reading alone (range scan, "channel busy"): from where it counts */
{
    return sq_fac ? sq_fth(f, 0, 0) + 24u : SQ_TH;
}

/* 8.4: the frequency the factory way (0x0800ED9C): moved by the radio's crystal trim from its calibration (memory
   chip 0xF216, 0-16, 8 = none; read at start-up by chx_init), 0.5 ppm a step, from the table at 0x08016578. */
static uint8_t xt_x;                               /* the trim XOR 8, so that 0 (a fresh start) means 8 */
#define xt_i (xt_x ^ 8u)
/* 8.4c: the FD6818 (4819) is told its band before every frequency: registers 0x1A and 0x40, first match from the
   top, nothing below 16 MHz. The values are from RadioFoundry's hardware notes on the Baofeng DM-32, which has
   the same chip. */
static const struct { uint16_t mhz, r1a, r40; } bandw[11] = {
    { 740, 0x1F80, 0x3AF0 }, { 370, 0x2F50, 0x39F0 }, { 260, 0x9F30, 0x385C }, { 185, 0x3F48, 0x38F0 },
    { 124, 0xAF28, 0x375C }, { 93, 0x4F44, 0x37F0 }, { 62, 0xBF24, 0x365C }, { 47, 0x5F42, 0x36F0 },
    { 31, 0xCF22, 0x355C }, { 24, 0x6F41, 0x35F0 }, { 16, 0xDF21, 0x345C } };
static void rf_freq(uint32_t f)
{
    uint32_t r, t = xt_i, d = t > 8u ? t - 8u : 8u - t;
    if (cp4819) {
        uint32_t b = 0;
        while (b < 11u && f < bandw[b].mhz * 100000u)
            b++;
        if (b < 11u && b != rf_band) {             /* only when the band changes (a sweep stays quick) */
            rf_band = (uint8_t)b;
            rf_write(0x1A, bandw[b].r1a);
            rf_write(0x40, bandw[b].r40);
        }
    }
    if (d) {                                       /* no crystal trim step: no divide and no change */
        d = udiv(f * d, 2000000u, &r);             /* 0.5 ppm a step (8.5: written so that it cannot overflow) */
        f = t > 8u ? f + d : f - d;
    }
    rf_write(0x38, f & 0xFFFFu);
    rf_write(0x39, f >> 16);
}

/* What the factory receive set-up (0x0800E2E8) writes, in its order. */
static uint8_t rf_plain;                            /* 9.1: the last full set-up left the registers the fast scan tune skips in their plain state (0 until one is made) */
static uint32_t rf_plain_ok(uint32_t sub, uint32_t am)   /* no tone, code, AM or own mode */
{
    return !sub && !am && RXM == 0u;
}
static void rf_tune(void)
{
    uint32_t f = rxf(), am = is_am();              /* 9.0: AM chosen in Settings or by a channel as well as Auto (#65) */
    uint32_t sub = rx_dcs() || rx_tone();          /* 9.0c: a receive tone or code is set */
    rf_plain = (uint8_t)rf_plain_ok(sub, am);      /* 9.1: a plain channel may then be reached by the fast tune */
    rf_write(0x37, cp4819 ? 0x1F0Fu : 0x9F1Fu);
    {   /* receive level: 8.5b Clear on a 4819 the DM-32's FD6818 word, 8.5a Clear on a 4829 its FD6818B word, Classic as 8.0h;
           9.0: narrow FM 3 steps more (half the deviation is half the sound); AM 6 steps more (#65: the factory
           plays everything at the top step, 15, with its calibrated gain; WaveX's Normal is 12 to 18 dB under that,
           which FM can afford and AM cannot: air band voices were nearly silent) */
        static const uint8_t ag[3][3] = { { 9, 13, 15 }, { 2, 6, 12 }, { 5, 9, 15 } };   /* Audio low, normal, high */
        uint32_t k = snd_wx ? 2u : cp4819 ? 0u : 1u, g = ag[k][aud_lv == 1u ? 0u : aud_lv == 2u ? 2u : 1u] + (am ? 6u : RXM == 2u ? 3u : 0u);
        rf_write(0x48, (k == 0u ? 0x31E0u : k == 1u ? 0xB380u : 0xB280u) | (g > 15u ? 15u : g));
    }
    rf_write(0x30, 0x0000);
    rf_freq(f);
    rf_write(0x43, RXM >= 2u && RXM != 3u ? 0x4048u : 0x3028u);  /* narrow receive filter for NFM and USB (the factory's two values) */
    sq_set(f);
    if (rx_dcs()) {                               /* DCS squelch (7.4): the chip is told which code to look for;
                                                     found = 0x0C bit 10, as the factory's check 0x0800F188 reads it */
        dcs_regs(rx_dcs(), dcs_pol(CH_RINV));
        rf_write(0x52, 0x0049);
    } else if (rx_tone()) {                       /* tone squelch: the chip is told which tone to look for */
        const uint16_t *t = tone_regs[rx_tone() - 1u];
        rf_write(0x51, t[1]);
        rf_write(0x07, t[2]);
        rf_write(0x07, t[3]);
        rf_write(0x52, t[4]);
    } else if (f >= 10800000u && f < 11800000u) {  /* VOR / localizer (8.0h): the tone detector on 1020 Hz,
                                                     found as four times 255 Hz like the weather alert's 1050 Hz */
        rf_write(0x51, 0x944A);
        rf_write(0x07, 0x1492);
        rf_write(0x52, 0x0049);
    } else {
        rf_write(0x51, 0x9000);
        rf_write(0x07, 0x0471);
        rf_write(0x07, 0x21CD);
        rf_write(0x52, 0x0049);
    }
    tone_lost = 0;
    if (!cp4819) {                                 /* the 4819 goes from idle straight to receive */
        rf_write(0x25, sub ? 0xE1BAu : 0xADA0u);   /* 9.0c: E1BA with a tone or code, as the factory
                                                      (0x08002478); ADA0 is its word for no tone, and with it the
                                                      tail detector fired all through a DCS transmission */
        rf_write(0x30, 0x0200);
    }
    rf_write(0x30, 0xBFF1u);                       /* 9.0f: plain receive with VOX on as well, as the factory program (BFF5 fed the chip's own VOX) */
    rf_write(0x31, rf_read(0x31) & ~0xCu);         /* 8.5e: the transmit compressor (bit 3) off while listening; 9.0f: so is the chip's VOX (bit 2) */
    if (am != am_on) {                             /* AM the factory's way (its routine 0x08001E4C, run in the
                                                      emulator: four writes for the air band, four to go back) */
        am_on = am;
        if (!cp4819) {
            rf_write(0x31, (rf_read(0x31) & 0xFFFEu) | am);
            rf_write(0x42, am ? 0x6F5Cu : 0x6B5Au);
            rf_write(0x2A, am ? 0x7434u : 0x7400u);
            rf_write(0x2B, am ? 0x0500u : 0x0000u);
        }
    }
    if (!cp4819 && !am_on) {                       /* 8.5a: FM audio words, the DM-32's or WaveX's */
        rf_write(0x2A, snd_wx ? 0x7400u : 0x6600u);
        rf_write(0x2B, snd_wx && !sub ? 0x0000u : 0xC000u);   /* 9.0c: with a receive tone or code the
                                                      detectors' DC canceller stays on (bit 15), whatever Sound says */
        rf_write(0x7E, snd_wx ? 0x303Eu : 0x302Eu);
    } else if (cp4819) {                           /* 8.5b: the 4819 the same way (the DM-32's FD6818 FM table);
                                                      AM and Classic keep the words of its start-up */
        uint32_t clr = !snd_wx && !am_on;
        rf_write(0x2A, clr ? 0x7400u : 0x6600u);
        rf_write(0x2B, clr || (!am_on && sub) ? 0xC000u : 0x0000u);   /* 9.0c: as above */
        rf_write(0x7E, clr ? 0x302Eu : 0x303Eu);
    }
    if ((RXM == 4u) != usb_on) {                   /* USB (8.0h), as the UV-K5 firmware: zero IF, no AFC */
        usb_on = RXM == 4u;
        rf_write(0x3D, usb_on ? 0u : 0x2AABu);
        rf_write(0x73, usb_on ? rf_read(0x73) | 0x10u : rf_read(0x73) & ~0x10u);
    }
    R32(GPIOC + BRR) = RX_A | RX_B | TX_A | TX_B;
    R32(GPIOC + BSRR) = f < 30000000u ? RX_A : RX_B;        /* PC0 = VHF path, confirmed on the radio */
    rf_write(0x21, 0x06D8);                        /* DTMF detector, as the open UV-K5 firmware sets it */
    rf_write(0x24, rx_dcs() ? 0u : 0xC17Fu);       /* 9.0c: off beside a receive code */
    if (is_open)
        rf_audio(1);
    hi = lo = 0;
    dw_phase = 0;
}

static void rf_sleep(void)                          /* the factory's chip sleep: idle, then its sleep word */
{
    rf_write(0x30, 0x0000);
    rf_write(0x37, 0x1D00);
}
static void rf_wake_word(void)                      /* the factory's wake word, then a short settle before rf_tune() */
{
    rf_write(0x37, cp4819 ? 0x1D0Fu : 0x9D1Fu);
    delay_ms(8);
}

static void rf_start(void)
{
    sq_wok = 0;                                    /* the chip starts again: sq_set must write both words */
    R32(GPIOC + BRR) = RX_A | RX_B | TX_A | TX_B | SPK | LAMP | RF_SCK | RF_SDA;
    R32(GPIOC + BSRR) = RF_SCN;
    for (uint32_t i = 0; i < 5; i++)
        make_output(GPIOC, i);
    R32(GPIOC + BRR) = 1u << 6;                    /* PC6: red lamp, held off (no transmit) */
    make_output(GPIOC, 6);
    make_output(GPIOC, 7);
    for (uint32_t i = 13; i < 16; i++)
        make_output(GPIOC, i);
    delay_ms(50);
    {
        /* The FD6818's start-up (register 0 reads 4819): reset, then the values RadioFoundry's hardware notes give
           for this chip in the Baofeng DM-32, which the open UV-K5 firmware (the same chip family) uses too:
           supply, gain tables, PLL, band threshold, and the DM-32's 0x25 and 0x77. Microphone register as on the
           UV-K5 (this radio's microphone sits on the chip, as there). The squelch glitch words are this firmware's own, the same on both chips. The
           tone-dialling table (0x09) comes from the list below, the same sixteen values. Audio level, band
           words, deviation and the rest are set where they are used. */
        static const uint8_t fd18[] = {
            0x00,0x80,0x00, 0x00,0x00,0x00, 0x37,0x1D,0x0F,
            0x13,0x03,0xBE, 0x12,0x03,0x7B, 0x11,0x02,0x7B, 0x10,0x00,0x7A, 0x14,0x00,0x19, 0x49,0x2A,0x38, 0x7B,0x84,0x20,
            0x1F,0x54,0x54, 0x25,0xC1,0xBA, 0x77,0x88,0xEF, 0x3E,0xA0,0x37, 0x19,0x10,0x41, 0x7D,0xE9,0x40,
            0x4D,0xA0,0x15, 0x4E,0x5C,0x10 };
        const uint8_t *t;
        uint32_t n;
        for (uint32_t i = 0; i < sizeof rf_init_seq; i += 3) {    /* first exactly what 8.4 (and the factory) writes */
            if (rf_init_seq[i] == 0xFFu)
                rf_write(0x40, (rf_read(0x40) & 0xF000u) | 0x050Au);
            else
                rf_write(rf_init_seq[i], ((uint32_t)rf_init_seq[i + 1] << 8) | rf_init_seq[i + 2]);
        }
        chip_id19 = rf_read(0) == 0x4819u;         /* then which chip it is: only a 4819 is set up again */
        cp4819 = chip_id19 && chip_set != 1u;      /* a chip that reads 4829 never gets the 4819's values */
        rf_band = 0xFF;
        for (uint32_t pass = cp4819 ? 0u : 2u; pass < 2u; pass++) {
            if (!pass)
                t = fd18, n = sizeof fd18;
            else
                t = rf_init_seq, n = sizeof rf_init_seq;
            for (uint32_t i = 0; i < n; i += 3) {
                if (cp4819 && pass && t[i] != 0x09u)   /* of the 4829's list the 4819 only gets the 0x09 table */
                    continue;
                if (t[i] == 0xFFu)
                    rf_write(0x40, (rf_read(0x40) & 0xF000u) | 0x050Au);
                else
                    rf_write(t[i], ((uint32_t)t[i + 1] << 8) | t[i + 2]);
            }
        }
    }
    am_on = 2;                                     /* 8.0h: the first rf_tune() writes the FM audio filters (0x2B etc.) */
    rf_audio(0);                                   /* audio muted until the squelch opens */
}

static uint32_t fmw_off, fmw_open, fmw_hi, fmw_lo, fmw_hold;   /* FM watch: off (setting), a voice on the other side is playing */
static uint8_t fm_sleep;                           /* FM broadcast: the radio chip is in rf_sleep() */
static void fm_watch_arm(void);
static uint16_t fm_preset;                     /* 10.4scan: saved FM station on the tuned frequency, plus one; 0 = none */
static uint8_t fm_mono;                        /* 10.4scan: the tuned station is set to mono */
static uint32_t fm_reg2(uint32_t quiet)        /* FM chip register 02H: mute on a seek step, and force mono */
{
    return (quiet ? FM_REG2 & ~0x4000u : FM_REG2) | (fm_mono ? FM_MONO : 0u);
}
static void fm_set(uint32_t quiet)
{
    uint32_t idx = fm - 650u;                      /* fm is in 100 kHz steps; the factory routine does the same */
    fm_write(0x02, fm_reg2(quiet));
    if (idx >= 110u)
        fm_write(0x03, ((idx - 110u) << 6) | 0x18u);
    else {
        fm_write(0x07, 0x0202);
        fm_write(0x03, (idx << 6) | 0x1Cu);
    }
    fm_write(0x05, 0x00EF);
    delay_ms(60);
    if (quiet)                                     /* 8.5e: a seek step: stays muted */
        return;
    if (fmw_open)                                  /* a voice is playing: the music stays quiet */
        fm_write(0x02, fm_reg2(1));
    else
        R32(GPIOC + BSRR) = SPK;
}

static void fm_retune(void)                        /* 10.4scan: tune the station again; the RDS data stays */
{
    fm_preset = (uint16_t)fmx_find(fm);
    fm_mono = fm_preset && (fmx[fm_preset - 1u].flags & 1u) ? 1u : 0u;
    fm_set(0);
}
static void draw_name(void);
static void draw_status(void);
static void draw_meter(uint32_t force);
static void draw_info(void);
static void fm_sound_end(void)                     /* end any FM watch voice, then radio-chip state and FM music back */
{
    uint32_t ended = fmw_open;
    if (ended) {                                   /* a sound or setting change ends the other side's voice */
        fmw_open = 0;
        squelch(0);
        R32(GPIOA + BRR) = FM_SEL;                 /* back to the FM chip */
    }
    fm_watch_arm();                                /* sleep the radio chip when watch is off, else listen again */
    fm_retune();                                   /* FM music and the speaker amp on */
    if (ended && !in_menu && !bl_dark) {
        draw_name();
        draw_status();
        draw_meter(1);
        draw_info();
    }
}
static void fm_tune(void)
{
    rds_reset();
    fm_retune();
    uint32_t q = fmw_open ? 1u : 0u;               /* fresh RDS decoder: no old group or bad lock */
    fm_write(0x02, fm_reg2(q) & ~0x0008u);
    fm_write(0x02, fm_reg2(q));
}

/* 10.4scan: the top knob in FM radio. Saved stations are stepped in preset (list) order, wrapping at
   the ends. Off the list, the knob goes to the nearest saved station above (up) or below (down), and
   wraps to the lowest or highest at the band edge. With no saved stations it steps 0.1 MHz. */
static void fm_next(uint32_t up)
{
    if (!fmx_n) {
        fm = up ? (fm < 1080u ? fm + 1u : 875u) : (fm > 875u ? fm - 1u : 1080u);
        return;
    }
    uint32_t cur = fmx_find(fm);                   /* saved station on fm, plus one; 0 = not saved */
    if (cur) {
        if (up)
            cur = cur < fmx_n ? cur + 1u : 1u;
        else
            cur = cur > 1u ? cur - 1u : fmx_n;
        fm = fmx[cur - 1u].f;
        return;
    }
    uint32_t best = 0;                             /* off the list: nearest saved frequency above / below */
    for (uint32_t i = 0; i < fmx_n; i++) {
        uint32_t f = fmx[i].f;
        if (up ? f > fm : f < fm) {
            if (!best || (up ? f < fmx[best - 1u].f : f > fmx[best - 1u].f))
                best = i + 1u;
        }
    }
    if (!best) {                                   /* past the end: the lowest (up) or the highest (down) */
        best = 1;
        for (uint32_t i = 1; i < fmx_n; i++)
            if (up ? fmx[i].f < fmx[(best - 1u)].f : fmx[i].f > fmx[best - 1u].f)
                best = i + 1u;
    }
    fm = fmx[best - 1u].f;
}

/* 8.5e: FM broadcast seek and scan. P2 / P1 seek up / down to the next station, # scans (5 s on each
   station, then on); any other key, or the same key again, stops. One 100 kHz step per pass of the main
   loop, muted; a station = the chip's "FM true" flag with a fair signal, or a strong signal. */
static uint8_t fms_dir, fms_scan;                  /* 0 off, 1 up, 2 down */
static uint16_t fms_n, fms_hold;
static void note(const char *s);
static void draw_freq(void);
static void draw_status(void);
static void bump(uint32_t up);
static void fms_stop(void)
{
    if (!fms_dir)
        return;
    fms_dir = fms_scan = 0;
    fms_hold = 0;
    fm_tune();
    draw_status();
}
static void fms_start(uint32_t up, uint32_t scan)
{
    fms_dir = up ? 1u : 2u;
    fms_scan = (uint8_t)scan;
    fms_n = fms_hold = 0;
    rds_reset();
    R32(GPIOC + BRR) = SPK;
    note(scan ? "Scanning FM" : up ? "Seeking up" : "Seeking down");
}
static void fms_step(void)
{
    uint32_t r, v;
    if (fms_hold) {                                /* scan: listening to the station found */
        if (--fms_hold)
            return;
        R32(GPIOC + BRR) = SPK;
        rds_reset();
        if (!bl_dark)
            note("Scanning FM");
    }
    bump(fms_dir == 1u);
    fm_set(1);
    r = fm_read(0x0B);
    v = (r >> 9) & 0x7Fu;
    if (!bl_dark)
        draw_freq();
    if (((r & 0x100u) && v >= 20u) || v >= 34u) {
        fms_n = 0;
        fm_tune();
        if (!bl_dark)
            draw_status();
        if (fms_scan)
            fms_hold = 2500;                       /* about 5 s at 2 ms a pass */
        else {
            fms_dir = 0;
            if (!bl_dark)
                note("Station");
        }
    } else if (++fms_n >= 206u) {                  /* once round the band: nothing */
        fms_dir = fms_scan = 0;
        fm_tune();
        if (!bl_dark)
            note("No station found");
    }
}

static void fm_on(void)
{
    squelch(0);
    if (fmw_off) {
        rf_sleep();                                /* FM watch off: the radio chip sleeps while the FM chip plays */
        fm_sleep = 1;
    } else {
        rf_write(0x30, 0x0000);                    /* FM watch on: idle as before; fm_watch_arm() tunes it */
        fm_sleep = 0;
    }
    R32(GPIOA + BRR) = FM_SEL;
    delay_ms(20);
    fm_dev = 0;
    fm_write(0x02, 0x0002);
    if (fm_nak) {                                  /* nobody at 0x60: the chip sits at its standard address */
        fm_dev = 1;
        fm_write(0x02, 0x0002);
    }
    delay_ms(10);
    fm_write(0x02, FM_REG2);
    delay_ms(10);
    for (uint32_t i = 0; i < sizeof fm_init_seq / sizeof fm_init_seq[0]; i += 2)
        fm_write(fm_init_seq[i], fm_init_seq[i + 1]);
    fm_tune();
    fm_watch_arm();                                /* the radio chip listens on the other side meanwhile */
}

static void fm_off(void)
{
    fms_dir = fms_scan = 0;
    fms_hold = 0;
    rds_reset();
    if (fmw_open) {                                /* leaving FM while a voice played: that ends too */
        fmw_open = 0;
        squelch(0);
    }
    R32(GPIOC + BRR) = SPK;
    fm_write(0x02, FM_REG2 & 0xBFFEu);
    delay_ms(10);
    R32(GPIOA + BSRR) = FM_SEL;
    if (!in_menu)                                  /* 10.4scan: clear the large FM name and its higher dot on the home screen only */
        lcd_rect(16, 24, 212, 38, C_TILE);
}

/* ---- the screen ----------------------------------------------------------------------------- */
#define Y_NAME  (theme == THEME_AU_LIGHT ? 62u : 38u)   /* 8.5c: AU Light swaps the name and frequency lines (#11) */
#define Y_FREQ  (mode == M_FM ? 62u : theme == THEME_AU_LIGHT ? 38u : 62u)   /* 10.4scan: FM keeps the frequency below the bigger name in every theme */
#define Y_CHIP  106u
#define Y_SLAB  135u
#define Y_METER 157u
#define Y_DLAB  174u
#define Y_INFO  192u
#define Y_OTHER 216u
/* 10.4scan: the two GPS lines at the bottom of the home screen use rows 285-318; the home cards end at row 283. */
#define Y_CARD_BOT 284u
#define Y_GPS      285u
#define Y_GPS2     (Y_GPS + 17u)
/* 9.9: 1VFO (Settings > Display): the main card fills the screen, with no other-side card. */
#define Y_NAME1  39u
#define Y_FREQ1  65u
#define Y_UNIT1  122u
#define Y_CHIP1  142u
#define Y_SLAB1  186u
#define Y_METER1 209u
#define Y_DLAB1  238u
#define Y_INFO1  258u
/* 10.4scan: FM radio layout. No bank numbers at the top; the card starts at row 23 and the station name
   is drawn larger in that header. In 2VFO the FM signal meter moves up from row 157 to 140 so the two
   medium RDS lines fit below it; 1VFO keeps its meter (209-230) with the RDS lines below it. Through
   FM watch the RDS lines stay (dimmed), so the voice meter keeps those slots: 2VFO at row 140 with ticks
   only, 1VFO S labels at row 186 and meter at row 209 with no dBm labels. */
#define FM_NAME_Y  (vfo1 ? 27u : 26u)              /* top of the twice-size station name */
#define FM_METER_Y 140u                            /* 2VFO FM signal meter (no scale label) */
#define FM_PS_Y    (vfo1 ? 236u : 159u)            /* RDS station name and programme type line */
#define FM_RT_Y    (vfo1 ? 260u : 185u)            /* RDS radio text line */

#include "fontfrq.h"
static const uint8_t cut8[6] = { 5, 3, 2, 1, 1, 0 };

static const uint8_t cut12[9] = { 9, 6, 5, 4, 3, 2, 1, 1, 1 };
static void rr(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color, const uint8_t *cut, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        lcd_rect(x + cut[i], y + i, w - 2u * cut[i], 1, color);
        lcd_rect(x + cut[i], y + h - 1u - i, w - 2u * cut[i], 1, color);
    }
    lcd_rect(x, y + n, w, h - 2u * n, color);
}
#define rcard(x, y, w, h, c) rr(x, y, w, h, c, cut12, 9)

static void text_c(const Font *f, uint32_t y, const char *s, uint32_t fg, uint32_t bg)   /* centred */
{
    uint32_t n = 0;
    while (s[n]) n++;
    text(f, n * f->w < 240u ? (240u - n * f->w) >> 1 : 0, y, s, fg, bg);
}

static uint32_t slen(const char *p)
{
    uint32_t n = 0;
    while (p[n])
        n++;
    return n;
}

/* 10.3s: the medium font at twice its size, for the SCANNING word. One window for the whole string. */
static void text2(const Font *f, uint32_t x, uint32_t y, const char *s, uint32_t fg, uint32_t bg)
{
    uint32_t n = slen(s), w = n * f->w * 2u, h = f->h * 2u, sh[4];
    if (!n || x + w > WIDTH || y + h > HEIGHT)
        return;
    fg = cx(fg);
    bg = cx(bg);
    for (uint32_t a = 0; a < 4; a++)
        sh[a] = (mix(fg >> 11, bg >> 11, a) << 11) | (mix((fg >> 5) & 63u, (bg >> 5) & 63u, a) << 5) | mix(fg & 31u, bg & 31u, a);
    lcd_window(x, y, w, h);
    for (uint32_t row = 0; row < f->h; row++) {
        knob_poll();
        for (uint32_t rep = 0; rep < 2u; rep++) {
            for (uint32_t ci = 0; ci < n; ci++) {
                uint32_t c = (uint8_t)s[ci] - f->first, a = 0, b = 0;
                if (c < f->count) {
                    a = f->lead[c];
                    b = a + f->off[c + 1u] - f->off[c];
                }
                const uint8_t *p = f->bits + (c < f->count ? f->off[c] : 0u);
                for (uint32_t col = 0; col < f->w; col++) {
                    uint32_t idx = row * f->w + col, byte = idx >> 2;
                    uint32_t v = byte >= a && byte < b ? (p[byte - a] >> (6u - 2u * (idx & 3u))) & 3u : 0u;
                    uint32_t px = sh[v];
                    wr_byte(px >> 8);
                    wr_byte(px & 0xFFu);
                    wr_byte(px >> 8);
                    wr_byte(px & 0xFFu);
                }
            }
        }
    }
    R32(GPIOC + BSRR) = LCD_CS;
}

#define TB_BATT_X  (theme == THEME_AU_LIGHT ? 148u : 204u)
#define TB_BARS_X  (theme == THEME_AU_LIGHT ? 90u : 146u)
#define TB_GPS_X   (theme == THEME_AU_LIGHT ? 57u : 128u)
#define TB_BT_X    (theme == THEME_AU_LIGHT ? 75u : 112u)
static void batt_icon(void)
{
    uint32_t w = batt_bar();
    uint32_t x = TB_BATT_X;
    uint32_t ink = theme == THEME_AU_LIGHT ? 0xFFFFu : C_TEXT;
    char pct[5] = { ' ', ' ', ' ', '%', 0 };
    lcd_rect(x, 5, 23, 12, ink);
    lcd_rect(x + 23u, 8, 2, 6, ink);
    lcd_rect(x + 1u, 6, 21, 10, C_BAR);
    if (batt)
        lcd_rect(x + 2u, 7, w > 19u ? 19u : w, 8, w > 5u ? ink : C_RED);
    if (batt) {
        uint32_t r, q = udiv(batt_pct(), 10u, &r);
        pct[2] = (char)('0' + r);
        if (q) {
            uint32_t h = udiv(q, 10u, &r);
            pct[1] = (char)('0' + r);
            if (h)
                pct[0] = (char)('0' + h);
        }
    } else {
        pct[1] = '-';
        pct[2] = '-';
    }
    text(&F_S8, x - 35u, 2, pct, batt && w <= 5u ? C_RED : ink, C_BAR);
}

static uint32_t g_fix;
static void local_time(char *out);
static uint32_t us_dst(void);
static uint32_t s_level(void);
static void draw_bars(uint32_t level)              /* four signal bars in the status bar */
{
    for (uint32_t i = 0; i < 4; i++)
        lcd_rect(TB_BARS_X + i * 5u, 13 - i * 2u, 3, 4 + i * 2u, level > i * 3u ? (theme == THEME_AU_LIGHT ? 0xFFFFu : C_TEXT) : C_SEG);
}

static uint32_t bt_on, bt_link;                    /* Bluetooth setting / phone connected */
static char bt_name[16];                           /* the module's name, as the page reports it */
static uint32_t text_hush;                         /* listen turns: a text is arriving, keep the speaker shut */
static void bt_route(uint32_t on);
static void bt_power(void);
__attribute__((unused)) static void bt_rename(void);
static void bt_check(void);
static void menu_draw(void);
static void on_key(uint32_t k);
static void moff_open(void);
static void ck_open(void);
static void ck_key(uint32_t k);
static void ck_draw(void);
static void ck_init(void);
static void ck_poll(void);
static uint32_t ck_ring;
static void moff_update(void);
static void t_bg_stop(void);
static void t_retuned(void);
static void fc_open(void);
static void cc_open(void);
static void tl_open(void);
static void tl_key(uint32_t k);
static void hl_key(uint32_t k);
static void cw_key(uint32_t k);
static void rg2_key(uint32_t k);
static void hl_heard(uint32_t open);
static uint16_t hl_pk;
static void half_disc(uint32_t cx, uint32_t cy, uint32_t r, uint32_t color, uint32_t full);
/* The module's serial speed is not the cable's (the radio's lines came out as single junk bytes): find it.
   While a computer is linked and nothing sensible has come in, the speeds are tried in turn; two "?" or "S"
   lines from the computer at one speed settle it, kept until power-off. */
static const uint16_t bt_baud[10] = { 96, 48, 24, 192, 144, 384, 576, 288, 1152, 2304 };   /* hundreds of baud */
static uint32_t bt_bi, bt_ok, bt_wait, bt_good, cable_brr;
static void u1_speed(uint32_t brr)
{
    R32(0x40013800u) &= ~0x80u;                    /* anything still queued was for the old speed */
    u1q_r = u1q_w;
    for (uint32_t i = 0; i < 300000u && !(R32(0x4001381Cu) & 0x40u); i++)   /* let the last byte finish */
        ;
    R32(0x40013800u) &= ~1u;
    R32(0x4001380Cu) = brr;
    R32(0x40013800u) |= 1u;
}
static uint32_t bt_brr(void)                       /* the divider for the speed being tried */
{
    uint32_t r;
    return udiv(cable_brr * 1152u, bt_baud[bt_bi], &r);
}
static void bt_page_draw(void);
static void tn_page_draw(void);
static void tn_sub_key(uint32_t k);
static void bn_sub_key(uint32_t k);
static void of_open(void);
static const uint8_t bt_mark[13] = { 8, 12, 10, 73, 42, 28, 8, 28, 42, 73, 10, 12, 8 };   /* the Bluetooth mark */
static void bt_rune(uint32_t x, uint32_t y, uint32_t sc, uint32_t color)   /* the Bluetooth mark, 7 x 13 times sc */
{
    for (uint32_t r = 0; r < 13u; r++)
        for (uint32_t c = 0; c < 7u; c++)
            if (bt_mark[r] & (64u >> c))
                lcd_rect(x + c * sc, y + r * sc, sc, sc, color);
}
static void light_clock(void)
{
    char time[10];
    local_time(time);
    time[5] = 0;
    lcd_rect(180, 0, 60, 22, C_BAR);
    text(&F_S8, 192, 2, time[0] == '-' ? "--:--" : time, 0xFFFFu, C_BAR);
}

static void gps_status_pin(uint32_t x)
{
    static const uint8_t width[] = {4, 8, 10, 10, 10, 8, 6, 4, 2, 2};
    uint32_t ink = !gps_on ? C_BAR : g_fix ? C_GREEN : (theme == THEME_AU_LIGHT ? 0xFFFFu : C_DIM);
    for (uint32_t i = 0; i < sizeof width; i++)
        lcd_rect(x + 5u - width[i] / 2u, 5u + i, width[i], 1, ink);
    if (gps_on)
        lcd_rect(x + 3u, 8, 4, 3, C_BAR);
}

static void status_top(uint32_t level)          /* time left; percent, signal, battery right */
{
    char b[10];
    if (theme == THEME_AU_LIGHT) {
        lcd_rect(0, 0, WIDTH, 22, C_BAR);
        gps_status_pin(TB_GPS_X);
        if (bt_on)
            bt_rune(TB_BT_X, 5, 1, bt_link ? 0x5DFFu : 0xAD55u);
        batt_icon();
        draw_bars(level);
        light_clock();
        return;
    }
    lcd_rect(TB_BT_X - 1u, 4, 9, 15, C_BAR);
    if (bt_on)
        bt_rune(TB_BT_X, 5, 1, bt_link ? C_BLUE : C_DIM);
    batt_icon();
    draw_bars(level);
    local_time(b);
    if (b[0] != '-') {                             /* 12-hour: "4:39 AM" */
        uint32_t h = (uint32_t)(b[0] - '0') * 10u + (uint32_t)(b[1] - '0'), r, h12;
        char t[9];
        udiv(h, 12, &h12);
        if (!h12) h12 = 12;
        t[0] = h12 > 9u ? '1' : ' ';
        t[1] = (char)('0' + udiv(h12, 10, &r) * 0u + r);
        t[2] = ':'; t[3] = b[3]; t[4] = b[4]; t[5] = ' ';
        t[6] = h < 12u ? 'A' : 'P'; t[7] = 'M'; t[8] = 0;
        lcd_rect(0, 0, 106, 22, C_BAR);
        text(&F_MED, 14, 0, t[0] == ' ' ? t + 1 : t, C_TEXT, C_BAR);
    }
}

static uint32_t pill_w(uint32_t x, const char *s, uint32_t c, uint32_t pad, uint32_t gap)
{
    uint32_t w = slen(s) * 11u + pad, y = vfo1 ? Y_CHIP1 : Y_CHIP, h = vfo1 ? 36u : 28u;
    rcard(x, y, w, h, c);
    text(&F_MED, x + pad / 2u, y + (vfo1 ? 6u : 3u), s, theme == THEME_AU_LIGHT && c != C_GROUP ? 0xFFFFu : C_TEXT, c);
    return x + w + gap;
}
static uint32_t pill(uint32_t x, const char *s, uint32_t c)
{
    return pill_w(x, s, c, 14u, 6u);
}

static uint32_t s_of(uint32_t v);
static uint32_t s_meter_value(uint32_t v);
static uint32_t chan_at(uint32_t f);
static void draw_gps_home(void);
static void v4_digits(char *out, uint32_t v, uint32_t n)
{
    for (uint32_t i = n; i--;) {
        uint32_t r;
        v = udiv(v, 10, &r);
        out[i] = (char)('0' + r);
    }
}
static void v4_copy(char *out, const char *s, uint32_t n)
{
    uint32_t i = 0;
    while (i < n && s[i]) {
        out[i] = s[i];
        i++;
    }
    out[i] = 0;
}
static void draw_home4_bar(uint32_t i)
{
    uint32_t x = (i & 1u) ? 122u : 6u, y = i < 2u ? 40u : 164u, segs = 0;
    if (i == v4_active)
        segs = s_level();
    else if (w4_phase && i == w4_next && !ps_watch_look)
        segs = s_of(s_meter_value(rssi));
    for (uint32_t k = 0; k < 13u; k++) {
        uint32_t c = k >= segs ? C_SEG : k < 7u ? C_GREEN : k < 11u ? C_ORNG : C_RED;
        lcd_rect(x + 8u + k * 7u, y + 96u, 5, 8, c);
    }
}
static void draw_home4_tile(uint32_t i)
{
    if (i >= 4u)
        return;
    uint32_t x = (i & 1u) ? 122u : 6u, y = i < 2u ? 40u : 164u;
    uint32_t active = i == v4_active;
    lcd_rect(x, y, 112, 118, C_BG);
    rcard(x, y, 112, 118, active ? C_BLUE : C_GROUP);
    if (active)
        lcd_rect(x + 2u, y + 2u, 108, 114, C_TILE);
    else
        lcd_rect(x + 1u, y + 1u, 110, 116, C_TILE);
    char b[2];
    b[0] = (char)('A' + i);
    b[1] = 0;
    text(&F_MED, x + 8u, y + 5u, b, active ? C_TEXT : C_DIM, C_TILE);
    if (w4_phase && i == w4_next && !active && !ps_watch_look)
        text(&F_S8, x + 72u, y + 8u, "LOOK", C_ORNG, C_TILE);
    else if (active && is_open)
        text(&F_S8, x + 88u, y + 8u, "RX", C_GREEN, C_TILE);
    char fb[12], d[2];
    if (active && nentry) {
        uint32_t v = entry, r;
        char dg[6];
        for (uint32_t j = nentry; j--;) {
            v = udiv(v, 10, &r);
            dg[j] = (char)('0' + r);
        }
        for (uint32_t j = 0; j < 6u; j++) {
            uint32_t at = j < 3u ? j : j + 1u;
            fb[at] = j < nentry ? dg[j] : '-';
        }
        fb[3] = '.';
        fb[7] = 0;
        text(&F_MED, x + 8u, y + 29u, fb, C_ACCENT, C_TILE);
    } else if (!v4_f[i]) {
        text(&F_MED, x + 8u, y + 29u, "---.---", C_DIM, C_TILE);
    } else {
        uint32_t f = active ? rxf() : v4_f[i], r, rr, small = 0, mhz = udiv(f, 100000u, &r);
        if (mhz >= 1000u) {
            v4_digits(fb, mhz, 4u);
            fb[4] = '.';
            rr = r;
            v4_digits(fb + 5u, udiv(rr, 100u, &r), 3u);
            fb[8] = 0;
            text(&F_MED, x + 8u, y + 29u, fb, active ? C_TEXT : C_DIM, C_TILE);
        } else {
            v4_digits(fb, mhz, 3u);
            fb[3] = '.';
            v4_digits(fb + 4u, udiv(r, 10u, &small), 4u);
            fb[8] = 0;
            text(&F_MED, x + 8u, y + 29u, fb, active ? C_TEXT : C_DIM, C_TILE);
            d[0] = (char)('0' + small);
            d[1] = 0;
            text(&F_S8, x + 96u, y + 32u, d, active ? C_TEXT : C_DIM, C_TILE);
        }
    }
    char lnb[14];
    uint32_t lc = C_DIM, lx = 8u;
    if (active && sq_note) {
        v4_copy(lnb, ln, 13u);
        if (lnb[12])
            lx = 4u;
        lc = C_ORNG;
    } else if (!v4_f[i]) {
        v4_copy(lnb, "EMPTY", 12u);
    } else {
        uint32_t c = chan_at(v4_f[i]);
        if (active && rp_f && rp_f == freq && rp_name[0]) {
            v4_copy(lnb, rp_name, 12u);
            lc = C_TEXT;
        } else if (c) {
            v4_copy(lnb, CH(c - 1u).name, 12u);
        } else
            v4_copy(lnb, "VFO", 12u);
    }
    text(&F_S8, x + lx, y + 55u, lnb, lc, C_TILE);
    char ft[8];
    uint32_t fn = 0;
    if (mon) {
        ft[0] = 'M'; ft[1] = 'O'; ft[2] = 'N'; fn = 3u;
    } else {
        ft[0] = 'S'; ft[1] = 'Q'; ft[2] = ' '; ft[3] = (char)('0' + sql); fn = 4u;
    }
    ft[fn] = 0;
    text(&F_S8, x + 8u, y + 74u, ft, C_DIM, C_TILE);
    const char *md = is_am() ? "AM" : RXM == 2u ? "NFM" : RXM == 4u ? "USB" : "FM";
    text(&F_S8, x + 104u - slen(md) * 8u, y + 74u, md, C_DIM, C_TILE);
    if (active || (w4_phase && i == w4_next))
        draw_home4_bar(i);
}
static void draw_home4(void)
{
    lcd_clear();
    status_top(s_level());
    if (theme != THEME_AU_LIGHT)
        gps_status_pin(TB_GPS_X);
    for (uint32_t i = 0; i < 4u; i++)
        draw_home4_tile(i);
    draw_gps_home();
}

static void draw_status(void)
{
    uint32_t x;
    if (in_menu)
        return;
    if (home4()) {
        status_top(s_level());
        if (theme != THEME_AU_LIGHT)
            gps_status_pin(TB_GPS_X);
        for (uint32_t i = 0; i < 4u; i++)
            draw_home4_tile(i);
        return;
    }
    status_top(mode == M_FM ? 0 : s_level());
    if (theme != THEME_AU_LIGHT)
        gps_status_pin(TB_GPS_X);
    /* the pills inside the card: mode, squelch, lock / reverse / dual / side */
    lcd_rect(14, vfo1 ? Y_CHIP1 : Y_CHIP, 214, vfo1 ? 36u : 28u, C_TILE);
    if (mode == M_FM) {                            /* 10.4scan: preset number and stereo / mono beside FM RADIO */
        if (fmw_open || (fms_dir && !fms_hold)) {
            pill(18, "FM RADIO", C_BLUE);
            return;
        }
        x = pill_w(16u, "FM RADIO", C_BLUE, 12u, 5u);
        if (fm_preset) {
            uint32_t r;
            ln_clear(5);
            ln[0] = 'P';
            if (fm_preset >= 10u) {
                ln[1] = (char)('0' + udiv(fm_preset, 10u, &r));
                ln[2] = (char)('0' + r);
                ln[3] = 0;
            } else {
                ln[1] = (char)('0' + fm_preset);
                ln[2] = 0;
            }
            x = pill_w(x, ln, C_GREEN, 12u, 5u);
        }
        if (fm_mono)
            pill_w(x, "MONO", C_GROUP, 12u, 5u);
        else if (rds_st)
            pill_w(x, "ST", C_GREEN, 12u, 5u);
        else
            pill_w(x, "MONO", C_GROUP, 12u, 5u);
        return;
    }
    ln_clear(21);
    if (mode == M_CH) {
        ln_str(0, "CH");
        ln_num(3, CH(ch).num, 3, '0');
        ln[6] = 0;
    } else {
        ln_str(0, "VFO");
        ln[3] = 0;
    }
    x = pill(18, ln, C_BLUE);
    ln_clear(5);
    if (mon) ln_str(0, "MON");
    else { ln_str(0, "SQ "); ln[3] = (char)('0' + sql); ln[4] = 0; }
    x = pill(x, ln, C_ORNG);
    x = pill(x, klock ? "LOCK" : rev ? "REV" : dual ? "DUAL" : ab ? "B" : "A",   /* 9.1: no SCAN pill: the screen
                                                                                      says SCANNING */
             klock ? C_RED : rev ? C_ORNG : dual ? C_GREEN : C_GROUP);
}

/* The saved channel on (or within 1.25 kHz of) frequency f, plus one; 0 if none. GMRS beats FRS. */
static uint32_t chan_at(uint32_t f)
{
    uint32_t hit = 0, q = udiv(f, 125, &hit);
    hit = 0;
    for (uint32_t i = 0; i < NCHAN; i++) {
        if (chx_n && (!CHX_KEY[i] || ((CHX_KEY[i] - q + 1u) & 0xFFFu) > 2u))   /* empty, or not within one key: cannot be within 1.25 kHz */
            continue;
        uint32_t d = CH(i).f > f ? CH(i).f - f : f - CH(i).f;
        if (d < 125u && (!hit || CH(i).name[0] == 'G'))
            hit = i + 1u;
    }
    return hit;
}

static void scan_leave(void);
static void name_put(uint32_t color)              /* ln, left in the card where the name goes */
{
    if (home4()) {
        if (color != C_ORNG)
            sq_note = 0;
        draw_home4_tile(v4_active);
        return;
    }
    scan_leave();
    uint32_t n = 15;
    while (n && (ln[n - 1u] == ' ' || !ln[n - 1u])) n--;
    ln[n] = 0;
    if (vfo1) {
        lcd_rect(14, Y_NAME1, 198, 23, C_TILE);
        text(&F_MED, 18, Y_NAME1, ln, color, C_TILE);
        return;
    }
    if (theme != THEME_AU_LIGHT) {                 /* 8.5c: the other themes: the name in one line, as up to 8.5b */
        lcd_rect(14, Y_NAME, 190, 22, C_TILE);
        text(&F_MED, 18, Y_NAME, ln, color, C_TILE);
        return;
    }
    lcd_rect(14, Y_NAME, 190, 36, C_TILE);
    text(&F_MED, 18, Y_NAME + 7u, ln, color, C_TILE);   /* 8.5c: the sharp medium font (no doubled small one) */
}

/* 10.4scan: the FM station name line, larger. The header is rows 23-61 (2VFO) or 23-64 (1VFO); up to
   12 characters fit at twice the small font size, else the medium font is used. */
static void fm_name_put(uint32_t color)
{
    uint32_t n = 17;                               /* the medium font fits 17 characters at x = 18 */
    while (n && (ln[n - 1u] == ' ' || !ln[n - 1u]))
        n--;
    ln[n] = 0;
    lcd_rect(16, 24, 192, 38, C_TILE);
    if (n && n <= 12u)
        text2(&F_S8, 16, FM_NAME_Y, ln, color, C_TILE);
    else if (n)
        text(&F_MED, 18, FM_NAME_Y + 5u, ln, color, C_TILE);
}

/* A short message where the name is; the name comes back after a second and a half. */
static void note(const char *s)
{
    if (in_menu || bl_dark)
        return;
    ln_clear(21);
    ln_str(0, s);
    sq_note = 90;
    if (mode == M_FM)
        fm_name_put(C_ORNG);
    else
        name_put(C_ORNG);
}

static void draw_freq(void);

/* 9.2: one owner for the word on the screen. A scan that has no signal to show says SCANNING where the name
   and the frequency go, and every path that repaints them (a hop, Up or Down, Back, a priority look) asks
   here, so none can leave a channel name or frequency behind. A held signal keeps the channel. */
/* 9.1: the scan's own test for a channel it holds: the squelch is open on its own terms, with no monitor and a
   squelch level that can close. 10.4scan: Resume = Carrier also holds on any carrier, tone or code or not. */
static uint32_t scan_holds(uint32_t car)
{
    return sql && !mon && (scan_resume == 1u ? car : is_open);
}

static uint32_t scan_word(void)
{
    return scanning && !in_menu && !scan_hold && !scan_sig && !wx_alarm;
}

/* 9.2: while the scan looks for a signal, the word takes the place of the name and the frequency. The
   channel's name and frequency come back when the scan holds a signal (scan_hold), and the word comes
   back when the scan moves on. 10.3s: the word is twice the medium size, and it is painted once, not
   again on every carrier flicker. */
static void scan_clear(void)
{
    if (vfo1)
        lcd_rect(6, 39, 228, 101, C_TILE);
    else {
        lcd_rect(14, 38, 214, 64, C_TILE);         /* the name card and the frequency card, one after the other */
        lcd_rect(6, 39, 228, 63, C_TILE);          /* 10.4scan: the full card width, for the bank strip under the word */
    }
}

static void scan_leave(void)
{
    if (!scan_shown)
        return;
    if (!in_menu)
        scan_clear();
    scan_shown = 0;
}

static void scan_show(void)
{
    if (scan_shown)
        return;
    scan_clear();
    text2(&F_MED, (WIDTH - 8u * F_MED.w * 2u) >> 1, vfo1 ? 67u : 48u, "SCANNING", C_ORNG, C_TILE);
    /* 10.4scan: the banks this channel scan visits, under the word. The word's ink ends at row y + 35
       (the medium font has blank rows top and bottom): rows 83 in 2VFO and 102 in 1VFO. The 10 px bank
       text is rows 88-97 or 110-119, in the card (x 6-233, 228 px wide). */
    if (mode == M_CH && bank_sel)
        bank_strip(6u, 228u, vfo1 ? 108u : 86u);
    scan_shown = 1;
}

static void draw_name_std(void)
{
    if (in_menu)
        return;
    uint32_t color = C_TEXT;
    ln_clear(21);
    if (wx_alarm) {
        ln_str(0, "WEATHER ALERT");
        color = C_RED;
    } else if (nentry)
        ln_str(0, "Type frequency");
    else if (mode == M_CH) {
        ln_str(0, CH(ch).name);                 /* the channel's name, in the accent colour as before */
    }
    else if (mode == M_VFO) {
        uint32_t c = chan_at(freq);
        if (rp_f && rp_f == freq)                  /* a repeater of the list: its call sign */
            ln_str(0, rp_name);
        else if (c)
            ln_str(0, CH(c - 1u).name);
        else
        {
            ln_str(0, "VFO ");
            ln_str(4, step_name[step_i]);
            color = C_DIM;
        }
    }
    name_put(color);
}

/* 10.4scan: the FM radio station name, in the larger header (the bank numbers are hidden in FM). */
static void fm_draw_name(void)
{
    if (in_menu)
        return;
    uint32_t color = C_TEXT;
    ln_clear(21);
    if (wx_alarm) {
        ln_str(0, "WEATHER ALERT");
        color = C_RED;
    } else if (nentry)
        ln_str(0, "Type frequency");
    else if (fmw_open) {                           /* FM paused: who is talking on the other side */
        uint32_t c = other.mode == M_CH ? other.ch + 1u : chan_at(other.freq);
        ln_str(0, ab ? "A: " : "B: ");
        ln_str(3, c ? CH(c - 1u).name : "VFO");
        color = C_GREEN;
    } else if (fm_preset) {                        /* the saved FM station's name */
        char fn[FMX_NAME + 1];
        if (fmx_name(fn, fm_preset))
            ln_str(0, fn);
        else
            ln_str(0, "FM broadcast");
    } else
        ln_str(0, "FM broadcast");
    fm_name_put(color);
}

static void draw_freq_std(void)
{
    if (in_menu)
        return;
    uint32_t r, mhz, small = 0, want = mode == M_FM ? (ent_lead >= 8u ? 3u : 4u) : 6u;
    ln_clear(9);
    if (nentry) {
        /* digits typed so far, then dashes */
        uint32_t v = entry;
        char d[6];
        for (uint32_t i = nentry; i--;) {
            v = udiv(v, 10, &r);
            d[i] = (char)('0' + r);
        }
        for (uint32_t i = 0; i < want; i++) {
            uint32_t at = mode != M_FM ? (i < 3 ? i : i + 1) : want == 3u ? (i < 2 ? i + 2 : 5) : (i < 3 ? i + 1 : 5);
            ln[at] = i < nentry ? d[i] : '-';
        }
        ln[mode == M_FM ? 4 : 3] = '.';
    } else if (mode == M_FM) {
        mhz = udiv(fm, 10, &r);
        ln_num(1, mhz, 3, ' ');
        ln[4] = '.';
        ln[5] = (char)('0' + r);
    } else {
        mhz = udiv(rxf(), 100000, &r);              /* with reverse on: the input, where it listens */
        if (mhz >= 1000u) {                        /* Wide RX above 1 GHz: 1296.200 */
            ln_num(0, mhz, 4, ' ');
            ln[4] = '.';
            ln_num(5, udiv(r, 100, &small), 3, '0');
        } else {
            ln_num(0, mhz, 3, ' ');
            ln[3] = '.';
            ln_num(4, udiv(r, 10, &small), 4, '0');
        }
    }
    lcd_rect(14, Y_FREQ, 214, 40, C_TILE);
    {
        uint32_t x = 16, fg = nentry ? C_ACCENT : C_TEXT;
        char one[2] = { 0, 0 };
        for (uint32_t i = 0; ln[i] && i < 8u; i++) {
            if (ln[i] == '.') {                    /* a narrow dot */
                lcd_rect(x + 3u, Y_FREQ + 29u, 6, 6, fg);
                x += 11u;
            } else {
                if (ln[i] != ' ') {
                    one[0] = ln[i];
                    text(&F_FRQ, x, Y_FREQ, one, fg, C_TILE);
                }
                x += 24u;
            }
        }
        if (small && !nentry && mode != M_FM) {   /* 8.6: the fifth decimal (6.25 kHz steps: 145.71875) small, above MHz */
            one[0] = (char)('0' + small);
            text(&F_MED, x + 2u, Y_FREQ + 1u, one, fg, C_TILE);
        }
        text(&F_S8, x + 4u, Y_FREQ + 18u, "MHz", C_TEXT, C_TILE);
    }
}

/* 9.9: the 1VFO frequency line: the large 28 x 52 digit font, centred, with MHz on its own line. */
static void draw_freq_1(void)
{
    if (in_menu)
        return;
    uint32_t r, mhz, small = 0, want = mode == M_FM ? (ent_lead >= 8u ? 3u : 4u) : 6u;
    ln_clear(9);
    if (nentry) {
        uint32_t v = entry;
        char d[6];
        for (uint32_t i = nentry; i--;) {
            v = udiv(v, 10, &r);
            d[i] = (char)('0' + r);
        }
        for (uint32_t i = 0; i < want; i++) {
            uint32_t at = mode != M_FM ? (i < 3 ? i : i + 1) : want == 3u ? (i < 2 ? i + 2 : 5) : (i < 3 ? i + 1 : 5);
            ln[at] = i < nentry ? d[i] : '-';
        }
        ln[mode == M_FM ? 4 : 3] = '.';
    } else if (mode == M_FM) {
        mhz = udiv(fm, 10, &r);
        ln_num(1, mhz, 3, ' ');
        ln[4] = '.';
        ln[5] = (char)('0' + r);
    } else {
        mhz = udiv(rxf(), 100000, &r);
        if (mhz >= 1000u) {
            ln_num(0, mhz, 4, ' ');
            ln[4] = '.';
            ln_num(5, udiv(r, 100, &small), 3, '0');
        } else {
            ln_num(0, mhz, 3, ' ');
            ln[3] = '.';
            ln_num(4, udiv(r, 10, &small), 4, '0');
        }
    }
    lcd_rect(6, Y_FREQ1, 228, (Y_UNIT1 + 17u) - Y_FREQ1, C_TILE);
    uint32_t first = 0, last = 7, w = 0, x;
    while (first < 7u && ln[first] == ' ') first++;
    while (last > first && ln[last] == ' ') last--;
    for (uint32_t i = first; i <= last; i++)
        w += ln[i] == '.' ? 13u : 28u;
    x = w < 240u ? (240u - w) >> 1 : 0u;
    if (x < 14u) x = 14u;
    {
        uint32_t fg = nentry ? C_ACCENT : C_TEXT;
        char one[2] = { 0, 0 };
        for (uint32_t i = first; i <= last; i++) {
            if (ln[i] == '.') {
                lcd_rect(x + 2u, Y_FREQ1 + 37u, 8, 8, fg);
                x += 13u;
            } else {
                one[0] = ln[i];
                text(&F_BIG, x, Y_FREQ1, one, fg, C_TILE);
                x += 28u;
            }
        }
        if (small && !nentry && mode != M_FM) {
            uint32_t sx = x + 2u;
            if (sx + 8u > 234u) sx = x - 8u;
            one[0] = (char)('0' + small);
            text(&F_S8, sx, Y_FREQ1 + 2u, one, fg, C_TILE);
        }
    }
    text(&F_S8, 198u, Y_UNIT1, "MHz", C_TEXT, C_TILE);
}

static void draw_freq_au(void);
static void draw_name_au(void)
{
    if (in_menu)
        return;
    uint32_t color = C_TEXT;
    ln_clear(21);
    if (wx_alarm) {
        ln_str(0, "WEATHER ALERT");
        color = C_RED;
    } else if (mode != M_CH) {
        draw_freq_au();
        return;
    } else if (nentry)
        ln_str(0, "Type frequency");
    else
        ln_str(0, CH(ch).name);
    name_put(color);
}

static void draw_freq_au(void)
{
    if (in_menu)
        return;
    uint32_t r, mhz, small = 0;
    ln_clear(9);
    if (nentry) {
        /* digits typed so far, then dashes */
        uint32_t v = entry;
        char d[6];
        for (uint32_t i = nentry; i--;) {
            v = udiv(v, 10, &r);
            d[i] = (char)('0' + r);
        }
        for (uint32_t i = 0; i < 6u; i++) {
            uint32_t at = i < 3 ? i : i + 1;
            ln[at] = i < nentry ? d[i] : '-';
        }
        ln[3] = '.';
    } else {
        mhz = udiv(rxf(), 100000, &r);              /* with reverse on: the input, where it listens */
        if (mhz >= 1000u) {                        /* Wide RX above 1 GHz: 1296.200 */
            ln_num(0, mhz, 4, ' ');
            ln[4] = '.';
            ln_num(5, udiv(r, 100, &small), 3, '0');
        } else {
            ln_num(0, mhz, 3, ' ');
            ln[3] = '.';
            ln_num(4, udiv(r, 10, &small), 4, '0');
        }
    }
    if (mode != M_CH) {
        if (!wx_alarm && !sq_note) {
            name_put(nentry ? C_ACCENT : C_TEXT);
            text(&F_S8, 167, Y_NAME + 13u, "MHz", C_DIM, C_TILE);
        }
        ln_clear(21);
        uint32_t c = chan_at(freq);
        if (rp_f && rp_f == freq)
            ln_str(0, rp_name);
        else if (c)
            ln_str(0, CH(c - 1u).name);
        else {
            ln_str(0, "VFO ");
            ln_str(4, step_name[step_i]);
        }
        lcd_rect(14, Y_FREQ, 190, 22, C_TILE);
        text(&F_S8, 18, Y_FREQ, ln, C_DIM, C_TILE);
        return;
    }
    lcd_rect(14, Y_FREQ, 190, 22, C_TILE);
    ln_str(9, "MHz");
    ln[12] = 0;
    text(&F_S8, 18, Y_FREQ, ln, nentry ? C_ACCENT : C_DIM, C_TILE);
}

/* 8.5c: the home readout of #11 (the name large in channel mode) with AU Light; the other themes keep the 8.5b
   layout (the frequency large) */
static void draw_name(void)
{
    if (home4()) {
        draw_home4_tile(v4_active);
        return;
    }
    if (scan_word()) {                          /* 9.2: the one place the scan word is put on the screen, for both
                                                   themes, over the name and the frequency */
        scan_show();
        return;
    }
    scan_leave();                               /* 10.3s: the word is leaving: clear its tile first */
    if (mode == M_FM) fm_draw_name(); else if (vfo1) draw_name_std(); else if (theme == THEME_AU_LIGHT) draw_name_au(); else draw_name_std();
}
static void draw_freq(void)
{
    if (home4()) {
        draw_home4_tile(v4_active);
        return;
    }
    if (scan_word())                            /* 9.2: the scan word has this part of the screen while it looks */
        return;
    scan_leave();                               /* 10.3s: the word is leaving: clear its tile first */
    if (vfo1) draw_freq_1(); else if (mode == M_FM) draw_freq_std(); else if (theme == THEME_AU_LIGHT) draw_freq_au(); else draw_freq_std();
}

static void of_short(uint32_t at, int32_t s)       /* "+0.6", "+0.15", "-5.0", "+12.5", "+290" into ln (5 places) */
{
    uint32_t r, a = (uint32_t)(s < 0 ? -s : s), m = udiv(a, 100000, &r), d1 = udiv(r, 10000, &r), d2 = udiv(r, 1000, &r);
    ln[at++] = s < 0 ? '-' : '+';
    if (m >= 100u) {                               /* cross-band split: whole MHz only, to stay in 5 places (PR #40) */
        ln_num(at, m, 3, '0');
        return;
    }
    if (m >= 10u) {
        ln_num(at, m, 2, '0');
        at += 2;
    } else
        ln[at++] = (char)('0' + m);
    ln[at++] = '.';
    ln[at++] = (char)('0' + d1);
    if (d2 && m < 10u)
        ln[at] = (char)('0' + d2);
}

static void rds_draw_rt(void)                      /* 10.4scan: radio text in the medium font, below the station name; dimmed through FM watch */
{
    if (in_menu || mode != M_FM)
        return;
    uint32_t y = FM_RT_Y;
    lcd_rect(16, y, 208u, 23u, C_TILE);
    if ((fms_dir && !fms_hold) || rds_rt_len == 0)
        return;
    char out[RDS_RT_VIEW + 1u];
    uint32_t len = rds_rt_len, off = rds_scroll;
    if (len <= RDS_RT_VIEW) {
        for (uint32_t i = 0; i < len; i++)
            out[i] = rds_rt[i];
        out[len] = 0;
    } else {
        if (off >= len + 4u)
            off = 0;
        for (uint32_t i = 0; i < RDS_RT_VIEW; i++) {
            uint32_t j = off + i;
            char ch = ' ';
            if (j < len)
                ch = rds_rt[j];
            else if (j >= len + 4u)
                ch = rds_rt[j - len - 4u];
            out[i] = ch;
        }
        out[RDS_RT_VIEW] = 0;
    }
    text(&F_MED, 18, y, out, fmw_open ? C_DIM : C_TEXT, C_TILE);
}

static const char *const rds_pty_name[32] = {
    "", "NEWS", "AFFAIRS", "INFO", "SPORT", "EDUCATION", "DRAMA", "CULTURE",
    "SCIENCE", "VARIED", "POP", "ROCK", "EASY", "LIGHT CLASSIC", "SERIOUS", "OTHER MUSIC",
    "WEATHER", "FINANCE", "KIDS", "SOCIAL", "RELIGION", "PHONE-IN", "TRAVEL", "LEISURE",
    "JAZZ", "COUNTRY", "NATION", "OLDIES", "FOLK", "DOCUMENTARY", "ALARM TEST", "ALARM"
};
static void rds_draw_ps(void)                      /* 10.4scan: RDS station name (medium) and programme type below the meter; dimmed through FM watch */
{
    if (in_menu || mode != M_FM)
        return;
    uint32_t y = FM_PS_Y;
    lcd_rect(16u, y, vfo1 ? 214u : 208u, 23u, C_TILE);
    if (fms_dir && !fms_hold)
        return;
    char out[9];
    uint32_t n = 0;
    if (rds_ps_ok) {
        uint32_t a = 0, b = 8;
        while (a < b && (rds_ps[a] == ' ' || !rds_ps[a]))
            a++;
        while (b > a && (rds_ps[b - 1u] == ' ' || !rds_ps[b - 1u]))
            b--;
        for (uint32_t i = a; i < b; i++)
            out[n++] = rds_ps[i];
        out[n] = 0;
    }
    if (!n && !(rds_pty_ok && rds_pty))
        return;
    const char *p = rds_pty_ok && rds_pty ? rds_pty_name[rds_pty & 31u] : "";
    uint32_t ink = fmw_open ? C_DIM : C_TEXT;      /* FM watch: the last RDS lines stay, dimmed */
    if (n)
        text(&F_MED, 18u, y, out, ink, C_TILE);
    if (p[0])                                     /* programme type never takes the station-name place */
        text(&F_S8, (vfo1 ? 228u : 222u) - slen(p) * 8u, y + 3u, p, C_DIM, C_TILE);
}

static void draw_info(void)
{
    if (in_menu || home4())
        return;
    if (mode == M_FM) {
        rds_draw_ps();
        rds_draw_rt();
        return;
    }
    ln_clear(21);
    if (mode != M_FM) {
        ln_str(0, dmr_on ? "DMR" : is_am() ? "AM" : RXM == 2u ? "NFM" : RXM == 4u ? "USB" : "FM");
        if (mode == M_CH && (sk_get(ch) || tsk_get(ch)) && !ch_shift(ch))
            ln_str(3, sk_get(ch) ? "skip" : "lock");
        if (mode == M_CH) {
            const Chan *c = &CH(ch);
            int32_t sh = ch_shift(ch);
            if (sh)                                 /* repeater shift in MHz */
                of_short(3, sh);
            if (disp_tone()) {                      /* T: the channel's tone, A: the one heard (auto) */
                uint32_t r, hz = udiv(tone_regs[disp_tone() - 1u][0], 10, &r);
                ln[8] = c->tone ? 'T' : 'A';
                ln_num(9, hz, 3, ' ');
                ln[12] = '.';
                ln[13] = (char)('0' + r);
            } else if (chan_dcs()) {
                uint32_t d = chan_dcs();
                ln[8] = 'D';
                ln[9] = (char)('0' + ((d >> 6) & 7u));
                ln[10] = (char)('0' + ((d >> 3) & 7u));
                ln[11] = (char)('0' + (d & 7u));
            } else if (ad_code && ad_f == freq) {
                ln[8] = 'A'; ln[9] = 'D';
                ln[10] = (char)('0' + ((ad_code >> 6) & 7u));
                ln[11] = (char)('0' + ((ad_code >> 3) & 7u));
                ln[12] = (char)('0' + (ad_code & 7u));
            }
        } else {
            int32_t sh = vfo_shift();
            if (sh)                                 /* the offset in MHz, as for channels */
                of_short(3, sh);
            else
                ln_str(4, freq < 30000000u ? "VHF" : "UHF");
            if (disp_tone()) {
                uint32_t r, hz = udiv(tone_regs[disp_tone() - 1u][0], 10, &r);
                ln[8] = chan_tone() ? 'T' : 'A';
                ln_num(9, hz, 3, ' ');
                ln[12] = '.';
                ln[13] = (char)('0' + r);
            } else if (chan_dcs()) {
                uint32_t d = chan_dcs();
                ln[8] = 'D';
                ln[9] = (char)('0' + ((d >> 6) & 7u));
                ln[10] = (char)('0' + ((d >> 3) & 7u));
                ln[11] = (char)('0' + (d & 7u));
            } else if (ad_code && ad_f == freq) {
                ln[8] = 'A'; ln[9] = 'D';
                ln[10] = (char)('0' + ((ad_code >> 6) & 7u));
                ln[11] = (char)('0' + ((ad_code >> 3) & 7u));
                ln[12] = (char)('0' + (ad_code & 7u));
            }
        }
        if (rx_tone() || rx_dcs())
            ln_str(15, "TSQ");

    }
    {
        uint32_t n = 21;
        while (n && (ln[n - 1u] == ' ' || !ln[n - 1u])) n--;
        ln[n] = 0;
        if (n > 18u) ln[n = 18u] = 0;
        lcd_rect(vfo1 ? 74u : 72u, vfo1 ? Y_INFO1 + 1u : Y_INFO, vfo1 ? 156u : 154u, vfo1 ? 22u : 17u, C_TILE);
        text(&F_S8, 222u - n * 8u, vfo1 ? Y_INFO1 + 3u : Y_INFO, ln, C_DIM, C_TILE);
    }
}

/* S-meter. Signal reading to dBm is reading / 2 - 160 (the chip family's rule, not yet checked
   against a signal generator on this radio). S9 = -93 dBm, 6 dB per S-unit below it, then +10 dB steps:
   level 0-9 = S0-S9, 10-13 = S9+10 ... S9+40.
   9.5: the radio's noise floor reads about 42 dB high on this scale (S9+10 on an empty channel where
   the user expects S3-S5), so the meter subtracts an offset before it calls s_of(). 9.6: Settings >
   S-meter sets that offset in dB, 0-60, default 42; each dB is two raw counts. The squelch still uses
   the raw reading. */
#define S_METER_OFFSET_DEF 42u
static uint8_t meter_offset_db;
#define S_METER_STRONG (150u + (uint32_t)meter_offset_db * 2u)   /* raw reading the heard log marks green */
static uint32_t s_meter_value(uint32_t v)
{
    uint32_t off = (uint32_t)meter_offset_db * 2u;
    return v > off ? v - off : 0;
}
static uint32_t s_of(uint32_t v)
{
    uint32_t r, k;
    if (v < 38u)
        return 0;
    if (v < 134u)
        return udiv(v - 26u, 12, &r);
    k = udiv(v - 134u, 20, &r);
    return 9u + (k > 4u ? 4u : k);
}

/* The meter always follows the chip's reading (0x67), also with the Factory squelch shut and while a scan
   looks for a signal: the noise floor shows as its low S-level. Up to 9.3 the meter read S0 whenever the
   Factory squelch was shut or a scan was running, so the bars went dark on noise. 9.5/9.6 subtracts the
   meter offset (Settings > S-meter) so the noise floor reads S3-S5. */
static uint32_t s_level(void)
{
    return s_of(s_meter_value(rssi));
}

static uint32_t fm_level(void)                    /* 8.2: FM radio bars from the FM chip's own signal reading */
{
    static uint8_t n, lv;
    if (!(n++ & 31u)) {
        uint32_t v = (fm_read(0x0B) >> 9) & 0x7Fu, r;
        lv = (uint8_t)(v < 12u ? 0u : v >= 60u ? 12u : udiv(v - 12u, 4, &r));
    }
    return lv;
}
#define MTR_N   36u                                /* 9.8: meter segments across the scale */
#define MTR_X   32u
#define MTR_W   178u
#define MTR_BW  179u                               /* 10.3s: bar pixels across (36 segments at 5 px pitch) */
#define MTR_H   14u                                /* 10.4scan: full meter height (the audio bar is drawn over it) */
#define MTR_AH  3u                                 /* 10.4scan: voice audio overlay height (centred in the meter) */
#define MTR_S1  38u                                /* corrected reading: S1, -141 dBm */
#define MTR_S9  134u                               /* corrected reading: S9, -93 dBm */
#define MTR_V1  214u                               /* corrected reading: S9+40, -53 dBm */
#define MTR1_X  12u                                /* 9.9: 1VFO meter: wider segments, taller bar */
#define MTR1_W  215u
#define MTR1_Y  209u
#define MTR1_H  22u
#define MTR1_AH 4u                                 /* 10.4scan: voice audio overlay height (centred in the meter) */
/* 10.3s: voice audio overlay. Register 0x6F bits 6:0 (AF Tx/Rx Input Amplitude, dB) is the radio chip's
   audio detector; it is read while receive audio is open. The scale is not calibrated on this radio: 40 dB
   at the left end and 100 dB at the right (the compander thresholds in 0x28/0x29 are 56 and 86 dB). The FM
   broadcast chip has no audio-level register, so in FM radio the bar follows the FM signal level (it is not
   a sound reading). 10.4scan: the bar is red and sits in the middle of the full-height signal bar. */
#define AUD_DB_LO   40u
#define AUD_DB_SPAN 60u
#define AUD_FALL    3u                             /* pixels a look: fast attack, smooth release */
#define AUD_FG      C_RED                          /* 10.4scan: the voice audio bar colour */
static uint32_t aud_px;                            /* shown voice level: audio bar width in pixels */
static uint32_t mtr_x(uint32_t v)                  /* corrected reading to screen x */
{
    uint32_t r;
    return MTR_X + udiv((v - MTR_S1) * MTR_W, MTR_V1 - MTR_S1, &r);
}
static uint32_t mtr_xv(uint32_t v)                 /* corrected reading to screen x in the home layout in use */
{
    uint32_t r;
    if (vfo1)
        return MTR1_X + udiv((v - MTR_S1) * MTR1_W, MTR_V1 - MTR_S1, &r);
    return mtr_x(v);
}
static uint32_t mtr_segs(uint32_t v)               /* corrected reading to lit meter segments */
{
    uint32_t r, n;
    if (v < MTR_S1)
        return 0;
    if (v >= MTR_V1)
        return MTR_N;
    n = udiv((v - MTR_S1) * MTR_N + (MTR_V1 - MTR_S1) / 2u, MTR_V1 - MTR_S1, &r);
    return n ? n : 1u;
}
static void mtr_seg(uint32_t i, uint32_t segs)
{
    uint32_t c = i >= segs ? C_SEG : i < 20u ? C_GREEN : i < 32u ? C_ORNG : C_RED;
    if (vfo1)
        lcd_rect(MTR1_X + i * 6u, MTR1_Y, 5, MTR1_H, c);
    else
        lcd_rect(MTR_X + i * 5u, Y_METER, 4, MTR_H, c);
}
static void aud_paint(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t now)
{
    lcd_rect(x, y, w, h, C_GROUP);
    if (now)
        lcd_rect(x, y, now, h, AUD_FG);
}
static void aud_change(uint32_t x, uint32_t y, uint32_t h, uint32_t old, uint32_t now)
{
    if (now > old)
        lcd_rect(x + old, y, now - old, h, AUD_FG);
    else if (old > now)
        lcd_rect(x + now, y, old - now, h, C_GROUP);
}
static uint32_t fm_compact(void)                   /* 10.4scan: 2VFO FM meter/RDS layout: meter at row 140 (ticks only) so the RDS lines fit below, also in FM watch */
{
    return mode == M_FM && !vfo1;
}
static void draw_meter_scale(uint32_t numbers)     /* S values on top, dBm values below */
{
    static const char *const db_t[5] = { "-140", "-120", "-100", "-80", "-60" };
    char s[4] = { 'S', '1', 0, 0 };
    uint32_t i, x, yslab = vfo1 ? Y_SLAB1 : Y_SLAB, ydlab = vfo1 ? Y_DLAB1 : Y_DLAB;
    uint32_t x0 = vfo1 ? 6u : 14u, cw = vfo1 ? 228u : 214u;
    uint32_t compact = fm_compact();
    uint32_t ym = vfo1 ? MTR1_Y : compact ? FM_METER_Y : Y_METER, mh = vfo1 ? MTR1_H : MTR_H;
    /* clear the whole scale, meter and RDS block: the FM layout puts them in other rows than the
       standard scale, and the RDS lines use the medium font. 2VFO stops at x = 223 so it stays
       inside the card's rounded bottom corners (row 211 spans x = 15-224). */
    if (vfo1) {
        lcd_rect(x0, 178u, cw, 96u, C_TILE);
        lcd_rect(16u, 274u, 208u, 10u, C_TILE);
    } else
        lcd_rect(16u, 134u, 208u, 78u, C_TILE);
    if (!numbers) {                                /* FM chip reading is not in S units or dBm */
        if (!compact)
            text_c(&F_S8, yslab, "FM SIGNAL", C_DIM, C_TILE);
    } else if (!compact) {                         /* 10.4scan: 2VFO FM watch keeps the compact meter (ticks only) */
        for (i = 0; i < 5u; i++) {                 /* S1, S3, S5, S7, S9 */
            s[1] = (char)('1' + i * 2u);
            x = mtr_xv(MTR_S1 + i * 24u) - 8u;
            if (vfo1 && x < 6u) x = 6u;
            text(&F_S8, x, yslab, s, C_TEXT, C_TILE);
        }
        x = mtr_xv(MTR_S9 + 40u) - 12u;
        if (vfo1 && x > 210u) x = 210u;
        text(&F_S8, x, yslab, "+20", C_RED, C_TILE);
        x = mtr_xv(MTR_V1) - 12u;
        if (vfo1 && x > 210u) x = 210u;
        text(&F_S8, x, yslab, "+40", C_RED, C_TILE);
        if (mode != M_FM) {                        /* 1VFO FM watch: no dBm labels, the RDS station line sits there */
            for (i = 0; i < 5u; i++) {             /* dBm labels every 20 dB */
                x = mtr_xv(40u + i * 40u) - 16u;
                if (vfo1 && x < 8u) x = 8u;
                text(&F_S8, x, ydlab, db_t[i], C_TEXT, C_TILE);
            }
        }
    }
    for (i = 0; i < 9u; i++) {                     /* S1 to S9, long ticks at the labels */
        x = mtr_xv(MTR_S1 + i * 12u);
        lcd_rect(x, ym - ((i & 1u) ? 2u : 4u), 1, (i & 1u) ? 2u : 4u, (i & 1u) ? C_DIM : C_TEXT);
    }
    for (i = 0; i < 4u; i++) {                     /* S9+10 to S9+40 */
        x = mtr_xv(MTR_S9 + 20u + i * 20u);
        lcd_rect(x, ym - ((i & 1u) ? 4u : 2u), 1, (i & 1u) ? 4u : 2u, (i & 1u) ? C_RED : C_DIM);
    }
    for (i = 0; i <= 16u; i++) {                   /* dBm ticks from -140 to -60, every 5 dB */
        x = mtr_xv(40u + i * 10u);
        lcd_rect(x, ym + mh, 1, i % 4u ? 2u : 3u, i % 4u ? C_DIM : C_TEXT);
    }
}
static void draw_meter(uint32_t force)
{
    uint32_t level, segs, old, aold, aud = 0, fmchip = mode == M_FM && !fmw_open;
    uint32_t compact = fm_compact();
    uint32_t mx = vfo1 ? MTR1_X : MTR_X, my = vfo1 ? MTR1_Y : compact ? FM_METER_Y : Y_METER;
    uint32_t mw = vfo1 ? MTR1_W : MTR_BW, mh = vfo1 ? MTR1_H : MTR_H;
    uint32_t ah = vfo1 ? MTR1_AH : MTR_AH, ay = (mh - ah) >> 1;   /* 10.4scan: the audio bar is centred in the meter */
    if (in_menu || bl_dark)
        return;
    if (home4()) {
        uint32_t lv = s_level();
        if (lv != meter_bars) {
            meter_bars = lv;
            draw_bars(lv);
            draw_home4_bar(v4_active);
        }
        return;
    }
    if (fmchip) {
        uint32_t r;
        level = fm_level();
        segs = level * 3u;
        aud = udiv(level * mw, 12u, &r);           /* 10.4scan: no audio meter on the FM chip: the bar follows its signal level */
    } else {
        level = s_level();
        segs = mtr_segs(s_meter_value(rssi));
        if (is_open) {
            uint32_t db = rf_read(0x6F) & 0x7Fu;
            if (db > AUD_DB_LO) {
                db -= AUD_DB_LO;
                if (db > AUD_DB_SPAN)
                    db = AUD_DB_SPAN;
                aud = (db * mw * 1093u) >> 16;     /* mw / 60, rounded down */
            }
        }
    }
    aold = aud_px;
    if (force || (!is_open && !fmchip))
        aud_px = aud;
    else if (aud >= aud_px)
        aud_px = aud;
    else {
        uint32_t fall = scanning ? 1u : AUD_FALL, d = aud_px - aud;
        aud_px -= d > fall ? fall : d;
    }
    if (force)
        draw_meter_scale(!fmchip);
    if (force || level != meter_bars) {
        meter_bars = level;
        draw_bars(level);
    }
    old = meter_segs;
    if (force) {
        lcd_rect(mx, my, mw, mh, C_TILE);
        for (uint32_t i = 0; i < MTR_N; i++)
            mtr_seg(i, segs);
    } else if (segs != old) {
        uint32_t lo = segs < old ? segs : old, hi = segs < old ? old : segs;
        for (uint32_t i = lo; i < hi; i++)
            mtr_seg(i, segs);
    }
    meter_segs = segs;
    if (force || segs != old)                      /* 10.4scan: the bar crosses the signal segments: repaint it after them */
        aud_paint(mx, my + ay, mw, ah, aud_px);
    else if (aud_px != aold)
        aud_change(mx, my + ay, ah, aold, aud_px);
}

static uint8_t meter_txt_key;
static void draw_meter_text(void)                 /* "S9+20" at the card's bottom left */
{
    uint32_t lv;
    if (in_menu || mode == M_FM || bl_dark || home4())
        return;
    lv = s_level();
    if (lv + 1u == meter_txt_key)                  /* cached: repaint only when the text changes */
        return;
    meter_txt_key = (uint8_t)(lv + 1u);
    lcd_rect(16, vfo1 ? Y_INFO1 : Y_INFO, vfo1 ? 58u : 56u, vfo1 ? 23u : 17u, C_TILE);
    ln_clear(6);
    ln[0] = 'S';
    ln[1] = (char)('0' + (lv > 9u ? 9u : lv));
    if (lv > 9u) {
        ln[2] = '+';
        ln_num(3, (lv - 9u) * 10u, 2, '0');
    }
    ln[5] = 0;
    text(vfo1 ? &F_MED : &F_S8, 18, vfo1 ? Y_INFO1 : Y_INFO, ln, C_DIM, C_TILE);
}

static void rds_step(void)
{
    static uint8_t n;
    if (mode != M_FM)
        return;
    if (++n >= 8u) {                               /* about every 15 ms: the poll reads the blocks twice */
        n = 0;
        if (!fmw_open && (!fms_dir || fms_hold))
            rds_poll();
    }
    if (in_menu || bl_dark)
        return;                                    /* dirty flags catch up when the light returns */
    if (rds_st_dirty) {
        rds_st_dirty = 0;
        draw_status();
    }
    if (rds_ps_dirty) {
        rds_ps_dirty = 0;
        rds_draw_ps();
    }
    if (rds_rt_dirty) {
        rds_rt_dirty = 0;
        rds_scroll = rds_scroll_t = 0;
        rds_draw_rt();
    } else if (rds_rt_len > RDS_RT_VIEW && !fmw_open && (!fms_dir || fms_hold)
               && ++rds_scroll_t >= 250u) {
        rds_scroll_t = 0;
        if (++rds_scroll >= (uint16_t)rds_rt_len + 4u)
            rds_scroll = 0;
        rds_draw_rt();
    }
}

static void draw_rx(void)
{
    if (home4()) {
        draw_home4_tile(v4_active);
        return;
    }
    if (in_menu || scan_word())
        return;
    uint32_t c = (mode == M_FM || is_open) ? C_GREEN : C_TILE;   /* a dot by the name */
    if (vfo1) {
        uint32_t yd = mode == M_FM ? FM_NAME_Y + 5u : Y_NAME1;    /* 10.4scan: by the larger FM name */
        lcd_rect(216, yd + 7u, 12, 8, c);
        lcd_rect(218, yd + 5u, 8, 12, c);
        return;
    }
    uint32_t yd = mode == M_FM ? FM_NAME_Y + 5u : theme == THEME_AU_LIGHT ? Y_FREQ : Y_NAME;   /* 8.5c: by the large line */
    lcd_rect(210, yd + 7u, 12, 8, c);
    lcd_rect(212, yd + 5u, 8, 12, c);
}

/* The other side, small, at the bottom: "B 146.520 2M CALL". */
static void draw_other(void)
{
    uint32_t r, f = other.mode == M_CH ? CH(other.ch).f : other.freq, mhz;
    if (in_menu || vfo1 || home4())
        return;
    rcard(6, Y_OTHER, 228, Y_CARD_BOT - Y_OTHER, C_TILE);
    text(&F_S8, 18, Y_OTHER + 4u, ab ? "SIDE A" : "SIDE B", C_DIM, C_TILE);
    ln_clear(21);
    mhz = udiv(f, 100000, &r);
    ln_num(0, mhz, 3, ' ');
    ln[3] = '.';
    ln_num(4, udiv(r, 100, &r), 3, '0');
    ln_str(9, other.mode == M_CH ? CH(other.ch).name : "VFO");
    ln[18] = 0;
    text(&F_MED, 18, Y_OTHER + 22u, ln, C_TEXT, C_TILE);
    text(&F_S8, 18, Y_OTHER + 46u, other.mode == M_CH && CH(other.ch).tone ? "FM  TONE" : "FM", C_DIM, C_TILE);
}

/* 10.4scan: the scan banks as plain text in the 3x5 mini font at twice size (6x10 px a letter). The home
   screen top band (rows 23-36, below the status bar and its clock cell (rows 0-22) and over the blank top
   rows of the main card; the name text starts at row 38 in 2VFO and row 39 in 1VFO) shows all 15 bank
   numbers outside FM radio; in FM radio the strip is blank and the card starts at row 23, for the larger
   station name. White when the bank is on for scan, dim when off (all dim for All channels). Under the
   SCANNING word while a channel scan runs, the strip shows the banks on for scan with their names (or
   their numbers when a bank has no name) in white text. No badge or colour block sits behind the text. */
static const uint8_t bank_glyphs[][5] = {
    /* 0-9 */
    { 7, 5, 5, 5, 7 }, { 2, 6, 2, 2, 7 }, { 7, 1, 7, 4, 7 }, { 7, 1, 7, 1, 7 }, { 5, 5, 7, 1, 1 },
    { 7, 4, 7, 1, 7 }, { 7, 4, 7, 5, 7 }, { 7, 1, 2, 2, 2 }, { 7, 5, 7, 5, 7 }, { 7, 5, 7, 1, 7 },
    /* A-Z */
    { 7, 5, 7, 5, 5 }, { 6, 5, 6, 5, 6 }, { 7, 4, 4, 4, 7 }, { 6, 5, 5, 5, 6 }, { 7, 4, 7, 4, 7 },
    { 7, 4, 7, 4, 4 }, { 7, 4, 5, 5, 7 }, { 5, 5, 7, 5, 5 }, { 7, 2, 2, 2, 7 }, { 1, 1, 1, 5, 7 },
    { 5, 5, 6, 5, 5 }, { 4, 4, 4, 4, 7 }, { 5, 7, 7, 5, 5 }, { 5, 7, 5, 5, 5 }, { 7, 5, 5, 5, 7 },
    { 7, 5, 7, 4, 4 }, { 7, 5, 5, 7, 1 }, { 7, 5, 7, 5, 5 }, { 7, 4, 7, 1, 7 }, { 7, 2, 2, 2, 2 },
    { 5, 5, 5, 5, 7 }, { 5, 5, 5, 5, 2 }, { 5, 5, 7, 7, 5 }, { 5, 5, 2, 5, 5 }, { 5, 5, 2, 2, 2 },
    { 7, 1, 2, 4, 7 },
    /* space, then . , - / ? ! */
    { 0, 0, 0, 0, 0 }, { 0, 0, 0, 0, 2 }, { 0, 0, 0, 2, 4 }, { 0, 0, 7, 0, 0 }, { 1, 1, 2, 4, 4 },
    { 7, 1, 6, 0, 2 }, { 2, 2, 2, 0, 2 }
};
static uint32_t bank_glyph(char c)
{
    if (c >= 'a' && c <= 'z')
        c = (char)(c - 32);
    if (c >= '0' && c <= '9')
        return (uint32_t)(c - '0');
    if (c >= 'A' && c <= 'Z')
        return 10u + (uint32_t)(c - 'A');
    if (c == '.') return 37u;
    if (c == ',') return 38u;
    if (c == '-') return 39u;
    if (c == '/') return 40u;
    if (c == '?') return 41u;
    if (c == '!') return 42u;
    return 36u;
}
static void bank_char(uint32_t x, uint32_t y, char c, uint32_t fg)   /* one 3x5 glyph at twice size: 6x10 px */
{
    const uint8_t *g = bank_glyphs[bank_glyph(c)];
    for (uint32_t r = 0; r < 5u; r++)
        for (uint32_t k = 0; k < 3u; k++)
            if (g[r] & (4u >> k))
                lcd_rect(x + k * 2u, y + r * 2u, 2, 2, fg);
}
static void bank_run(uint32_t x, uint32_t y, const char *s, uint32_t n, uint32_t fg)   /* n glyphs, 8 px apart */
{
    for (uint32_t i = 0; i < n; i++)
        bank_char(x + i * 8u, y, s[i], fg);
}
static uint32_t bank_fit(char *out, uint32_t b, uint32_t k)   /* the bank's name cut to k letters (a number keeps
   both digits) and its text width: 6 px letters with 2 px between */
{
    uint32_t n = bank_cname(out, b);
    if (!n)
        n = bank_num(out, b);
    else if (n > k)
        n = k;
    out[n] = 0;
    return n * 8u - 2u;
}
static void bank_strip(uint32_t x0, uint32_t aw, uint32_t y)   /* the banks on for scan, as plain text centred in
   the x0..x0+aw strip at row y; long names shrink, or the text narrows, to fit */
{
    char tag[BANK_NLEN + 1];
    uint32_t n = 0, total, k, x, w, l;
    if (!bank_sel)
        return;
    for (uint32_t b = 0; b < BANK_N; b++)
        n += (bank_sel >> b) & 1u;
    for (k = BANK_NLEN; k; k--) {                  /* shrink long names, or many, to fit the strip */
        total = (n - 1u) * 6u;
        for (uint32_t b = 0; b < BANK_N; b++) {
            if (!((bank_sel >> b) & 1u))
                continue;
            total += bank_fit(tag, b + 1u, k);
        }
        if (total <= aw || k == 1u)
            break;
    }
    x = x0 + (total < aw ? ((aw - total) >> 1) : 0u);
    for (uint32_t b = 0; b < BANK_N; b++) {
        if (!((bank_sel >> b) & 1u))
            continue;
        w = bank_fit(tag, b + 1u, k);
        l = (w + 2u) >> 3;
        bank_run(x, y + 2u, tag, l, C_TEXT);
        x += w + 6u;
    }
}
static void bank_top(void)                           /* all 15 bank numbers in the top band (always the numbers, never
   the names): white when the bank is on for scan, dim when off (all dim for All channels) */
{
    char tag[3];
    uint32_t x = 9u;                               /* 9 single-digit and 6 two-digit numbers with 6 px gaps: 222 px */
    for (uint32_t b = 1u; b <= BANK_N; b++) {
        uint32_t n = bank_num(tag, b), on = (bank_sel >> (b - 1u)) & 1u;
        bank_run(x, 25u, tag, n, on ? C_TEXT : C_DIM);
        x += n * 8u + 4u;
    }
}
static void draw_banks(void)                         /* top bank numbers, redrawn in place: put back the wall and the
   card's rounded top rows under rows 23-36, then the numbers. 10.4scan: in FM radio the strip has no bank
   numbers; the card starts at row 23 instead, to give the larger station name more room. */
{
    if (in_menu || home4())
        return;
    if (mode == M_FM) {
        lcd_rect(0, 23, WIDTH, 16, C_WALL);
        for (uint32_t i = 0; i < 9u; i++)
            lcd_rect(6u + cut12[i], 23u + i, 228u - 2u * cut12[i], 1, C_TILE);
        lcd_rect(6u, 32u, 228u, 7u, C_TILE);
        lcd_rect(16u, 39u, 212u, 23u, C_TILE);        /* clear the old name and dot; draw_name and draw_rx repaint */
        return;
    }
    lcd_rect(0, 23, WIDTH, 14, C_WALL);
    for (uint32_t i = 0; i < 9u; i++)
        lcd_rect(6u + cut12[i], 30u + i, 228u - 2u * cut12[i], 1, C_TILE);
    bank_top();
}
static void draw_gps_home(void);
static void draw_all(void)
{
    if (home4()) {
        draw_home4();
        return;
    }
    draw_banks();
    draw_gps_home();
    draw_other();
    draw_name();
    draw_status();
    draw_freq();
    draw_meter(1);                                 /* 10.4scan: before draw_info, whose FM RDS line lies where the meter scale clears */
    meter_txt_key = 0;
    draw_meter_text();
    draw_info();
    draw_rx();
}

/* ---- actions --------------------------------------------------------------------------------- */
static void rp_match(void);
static void side_apply(void)                       /* the active side's own tuning: channel frequency, power and receive mode, or VFO repeater match */
{
    if (is_open)
        squelch(0);                                /* a new channel or side starts with its own squelch state */
    ch_mp = 0;
    if (rx_channel()) {
        freq = CH(ch).f;
        ch_mp = CH(ch).mp;
    } else
        rp_match();                                /* VFO or 4VFO grid: a repeater of the list here? its shift, tone and call */
}
static void retune(void)
{
    rev = 0;
    if (mode == M_FM) {
        R32(GPIOC + BRR) = SPK;
        fm_tune();
    } else {
        side_apply();
        rf_tune();
        t_retuned();                               /* still listening: the modem FIFO starts clean on the new frequency */
    }
    if (v4_ctx()) {
        if (v4_okf(freq) && v4_f[v4_active] != freq)
            v4_f[v4_active] = freq;
        v4_quiet = 0;
        w4_phase = w4_cnt = w4_hit = w4_hold = 0;
        sq_note = 0;
        if (home4()) {
            draw_home4_tile(v4_active);
            return;
        }
    }
    draw_freq();
    draw_name();
    draw_info();
    if (mode == M_FM)
        draw_status();                             /* 10.4scan: preset pill follows the new station */
}

/* 1: a scan does not stop on channel i: marked "skip" in the list or on the radio, locked out until power off
   (P1 during a scan), or outside the group chosen in Settings > Scan (All, Ham = 2 m and 70 cm, GMRS = 462/467 MHz,
   Air = 108-137 MHz, Other = the rest). */
static uint32_t scan_pass(uint32_t i)
{
    const Chan *c = &CH(i);
    uint32_t f = c->f;
    if (bank_sel && (!c->bank || !((bank_sel >> (c->bank - 1u)) & 1u)))
        return 1;
    if ((c->flags & CH_SKIP) || sk_get(i) || tsk_get(i))
        return 1;
    if (!scan_grp)                                 /* All: no range test */
        return 0;
    uint32_t ham = (f >= 14400000u && f <= 14800000u) || (f >= 22200000u && f <= 22500000u) || (f >= 42000000u && f <= 45000000u);
    uint32_t gm = f >= 46200000u && f <= 46800000u, air = f >= 10800000u && f < 13700000u;
    return scan_grp == 1u ? !ham : scan_grp == 2u ? !gm : scan_grp == 3u ? !air : scan_grp == 4u ? ham || gm || air : 0;
}

static uint32_t ch_key(uint32_t i)                  /* 0: an empty place */
{
    return chx_n ? CHX_KEY[i] : 1u;
}
static uint32_t ch_hide(uint32_t i)                 /* 1: an empty place */
{
    return !ch_key(i);
}
#define BANK_TXT 16u
/* Scan banks (10.4scan): every channel can belong to one of 15 banks. Settings > Banks chooses which banks
   the scan visits; bank_sel = 0 scans all channels. The mask is kept in the offsets page, BANK_WORD.
   Each bank can have a name of up to BANK_NLEN characters, kept from BANK_NAME_WORD: 4 half-words a
   bank, low byte first, zero padded. A missing or empty name (old saves) shows as "Bank N" or its number. */
static void scan_list_build(void);
static uint32_t bank_cname(char *out, uint32_t b)   /* the bank's own name, 0 if it has none */
{
    volatile const uint16_t *pg = (volatile const uint16_t *)OF_PAGE;
    uint32_t n = 0;
    if (!b || b > BANK_N || pg[511] != OF_MAGIC) {
        out[0] = 0;
        return 0;
    }
    for (; n < BANK_NLEN; n++) {
        uint16_t w = pg[BANK_NAME_WORD + (b - 1u) * 4u + (n >> 1)];
        uint8_t c = (uint8_t)((n & 1u) ? (w >> 8) : (w & 0xFFu));
        if (c < 0x20u || c > 0x7Eu)
            break;
        out[n] = (char)c;
    }
    out[n] = 0;
    return n;
}
static uint32_t bank_num(char *out, uint32_t b)    /* the bank number as text, 1 or 2 digits (never the name) */
{
    uint32_t r;
    if (b >= 10u) {
        out[0] = (char)('0' + udiv(b, 10u, &r));
        out[1] = (char)('0' + r);
        out[2] = 0;
        return 2;
    }
    out[0] = (char)('0' + b);
    out[1] = 0;
    return 1;
}
static void bank_name_words(const char *s, uint32_t n, uint32_t *val)   /* 4 half-words, low byte first;
    printable only, no leading or trailing spaces (all spaces clears the name) */
{
    uint32_t st = 0, m = 0;
    if (n > BANK_NLEN)
        n = BANK_NLEN;
    while (m < n && (uint8_t)s[m] >= 0x20u && (uint8_t)s[m] <= 0x7Eu)
        m++;
    n = m;
    while (st < n && s[st] == ' ')
        st++;
    while (n > st && s[n - 1u] == ' ')
        n--;
    s += st;
    m = n - st;
    for (uint32_t k = 0; k < 4u; k++) {
        uint32_t lo = 2u * k < m ? (uint8_t)s[2u * k] : 0u;
        uint32_t hi = 2u * k + 1u < m ? (uint8_t)s[2u * k + 1u] : 0u;
        val[k] = lo | (hi << 8);
    }
}
static void bank_name_save(uint32_t b, const char *s, uint32_t n)
{
    uint32_t idx[4], val[4];
    if (!b || b > BANK_N)
        return;
    bank_name_words(s, n, val);
    for (uint32_t k = 0; k < 4u; k++)
        idx[k] = BANK_NAME_WORD + (b - 1u) * 4u + k;
    of_write(idx, val, 4u);
}
static void bank_names_set(const uint8_t *d)        /* N command: 15 names, 8 characters each, bank 1 first; one page write */
{
    uint32_t idx[BANK_N * 4u], val[BANK_N * 4u], k = 0;
    for (uint32_t b = 0; b < BANK_N; b++) {
        bank_name_words((const char *)(d + b * BANK_NLEN), BANK_NLEN, &val[k]);
        for (uint32_t j = 0; j < 4u; j++)
            idx[k + j] = BANK_NAME_WORD + b * 4u + j;
        k += 4u;
    }
    of_write(idx, val, k);
}
static void bank_name(char *out, uint32_t b)        /* "None", its own name or "Bank N" */
{
    uint32_t q, r;
    if (!b) {
        out[0] = 'N'; out[1] = 'o'; out[2] = 'n'; out[3] = 'e'; out[4] = 0;
        return;
    }
    if (bank_cname(out, b))
        return;
    out[0] = 'B'; out[1] = 'a'; out[2] = 'n'; out[3] = 'k'; out[4] = ' ';
    q = udiv(b, 10, &r);
    if (q) {
        out[5] = (char)('0' + q);
        out[6] = (char)('0' + r);
        out[7] = 0;
    } else {
        out[5] = (char)('0' + r);
        out[6] = 0;
    }
}
static uint32_t bank_count(void)
{
    uint32_t n = 0;
    for (uint32_t b = 0; b < BANK_N; b++)
        n += (bank_sel >> b) & 1u;
    return n;
}
static uint32_t bank_first(void)                    /* the lowest bank selected, or 0 */
{
    for (uint32_t b = 0; b < BANK_N; b++)
        if ((bank_sel >> b) & 1u)
            return b + 1u;
    return 0;
}
static void bank_note(char *out)                    /* "All channels", "Bank N" or "N banks" */
{
    uint32_t n = bank_count();
    if (!bank_sel) {
        const char *s = "All channels";
        while ((*out++ = *s++) != 0)
            ;
        return;
    }
    if (n == 1u) {
        bank_name(out, bank_first());
        return;
    }
    {
        uint32_t r = 0, q = udiv(n, 10, &r);
        if (q) {
            out[0] = (char)('0' + q);
            out[1] = (char)('0' + r);
            out += 2;
        } else
            *out++ = (char)('0' + r);
    }
    out[0] = ' '; out[1] = 'b'; out[2] = 'a'; out[3] = 'n'; out[4] = 'k'; out[5] = 's'; out[6] = 0;
}
static void bank_save(void)
{
    of_put(BANK_WORD, bank_sel);
}
static void bank_cycle_step(uint32_t up)             /* Home knob: the next single bank, or All */
{
    uint32_t b = bank_sel && !(bank_sel & (bank_sel - 1u)) ? bank_first() : 0u;
    if (up)
        b = b ? (b < BANK_N ? b + 1u : 0u) : 1u;
    else
        b = b ? b - 1u : BANK_N;
    bank_sel = b ? 1u << (b - 1u) : 0u;
}
static void home_draw(void);
static void on_key(uint32_t k);
static void apps_launch(uint32_t i);
static void rev_toggle(void);
/* What a key can be given to do (8.5, Studio): 1 to 63 an app (as apps_launch numbers them), 40 hex + a key: as if
   that key were pressed, 80 lock, 81 reverse, 82 offset screen, 83 monitor, 84 next bank,
   87 channels <-> VFO (9.0e). */
static void set_mode(uint32_t m);
static void v4_enter(void);
static uint32_t v4_okf(uint32_t f);
static void side_act(uint32_t a)
{
    if (a < 0x40u)
        apps_launch(a);
    else if (a < 0x80u)
        on_key(a & 0x3Fu);
    else if (a == 0x80u) {
        klock ^= 1u;
        of_put(LOCK_WORD, klock ? 1u : 2u);          /* 8.5e (#21): remembered across power off */
        draw_status();
        note(klock ? "Keys locked" : "Keys unlocked");
    } else if (a == 0x81u)
        rev_toggle();
    else if (a == 0x82u)
        of_open();
    else if (a == 0x83u) {
        mon ^= 1u;
        draw_status();
    } else if (a == 0x84u)
        bank_step();
    else if (a == 0x87u) {                       /* 9.0e: channels <-> VFO (out of FM broadcast: back to where it was) */
        scanning = 0;
        set_mode(mode == M_FM ? before_fm : mode == M_CH ? M_VFO : M_CH);
        before_fm = mode;
    } else
        cm_open();
}
/* 9.1: the prebuilt scan list, the fast tune and the start of a scan. The list is built once, so a
   hop does not read channel records, skip flags and the group of every channel it passes. */
static void rf_hop(uint32_t f);
static void move(uint32_t up);
static void scan_list_build(void)
{
    uint32_t woke = chx_n ? xf_wake() : 0u;        /* keep the memory chip awake for the whole list */
    for (uint32_t i = 0; i < NCHAN; i++) {         /* empty places, other banks: bump() skips them */
        uint8_t m = (uint8_t)(1u << (i & 7u));
        if (scan_pass(i))
            sc_ok[i >> 3] &= (uint8_t)~m;
        else
            sc_ok[i >> 3] |= m;
    }
    if (woke)
        hw_release();
}
static uint32_t scan_list_any(void)
{
    for (uint32_t i = 0; i < NCHAN; i++)
        if (sc_ok[i >> 3] & (1u << (i & 7u)))
            return 1;
    return 0;
}
/* A plain FM channel needs only the frequency, the band words, the RX path and the squelch registers;
   a channel with its own mode, tone, code or AM needs the whole receive set-up. */
static void scan_tune(void)
{
    uint32_t was = rf_plain;
    scan_hops++;
    rev = 0;                                       /* 9.1: a hop listens on the channel's own frequency, not a repeater's input */
    if (mode != M_CH)                              /* VFO: step it, as before, but without the paint per hop */
        bump(1);
    side_apply();
    /* 9.1: the fast tune skips the tone words, the AM words and the filter. It is safe only when the last
       full set-up left them plain and this channel is plain too: a tone channel after a plain one, or a
       plain one after a tone, AM or a mode of its own, takes the whole set-up. 10.4scan: the same for VFO. */
    if (!was || !rf_plain_ok(rx_dcs() || rx_tone(), is_am()))
        rf_tune();
    else {
        uint32_t f = rxf();
        rf_hop(f);                                 /* frequency, band words, RX path: nothing else */
        sq_set(f);                                 /* squelch words: written only when they change */
    }
}

static void scan_start(void)                       /* 9.1: a scan from a key or from the apps screen */
{
    uint32_t was4 = home4();
    if (mode == M_CH) {
        scan_list_build();
        if (!scan_list_any()) {
            note("No channels to scan");
            return;
        }
        scanning = 1;
        if (!(sc_ok[ch >> 3] & (1u << (ch & 7u)))) {   /* start in the selected banks, not on a channel outside them */
            bump(1);
            retune();
            draw_status();
        } else if (was4) {                            /* leaving the grid: tune the selected channel first */
            rev = 0;
            side_apply();
            rf_tune();
            t_retuned();
        }
    } else
        scanning = 1;
    scan_hold = scan_wait = 0;
    scan_sig = 0;
    if (was4) {
        w4_phase = w4_cnt = w4_hit = w4_hold = 0;
        home_draw();                               /* the scan uses the normal layout until it stops */
        return;
    }
    draw_name();                                   /* 9.2: the screen says SCANNING (scan_word) until a signal */
}

static void ch_step(uint32_t up)                   /* next or previous channel; a scan follows its list */
{
    uint32_t tries = NCHAN;
    do {
        ch = up ? (ch + 1 < NCHAN ? ch + 1 : 0) : (ch ? ch - 1 : NCHAN - 1);
        if (ch_hide(ch) == 0u && (scanning == 0u || (sc_ok[ch >> 3] & (1u << (ch & 7u)))))
            break;                         /* a scan follows its list; otherwise over empty places */
    } while (--tries);
}
static void bump(uint32_t up)
{
    entry = nentry = 0;
    if (rx_channel())
        ch_step(up);
    else if (mode == M_VFO || v4_ctx()) {
        uint32_t s = rxm == 4u ? 10u : steps[step_i], lo = wide_rx ? 1400000u : 10000000u, top = wide_rx ? 185000000u : 60000000u;
        if (up) {
            freq = freq + s < top ? freq + s : lo;
            if (freq >= 66000000u && freq < 89400000u)      /* Wide RX: the chip has no 660-840 MHz; 840-894 is cell phones */
                freq = 89400000u;
        } else {
            freq = freq >= lo + s ? freq - s : top - s;
            if (freq >= 66000000u && freq < 89400000u)
                freq = 66000000u - s;
        }
    } else {
        if (up)
            fm = fm < 1080u ? fm + 1 : 875u;
        else
            fm = fm > 875u ? fm - 1 : 1080u;
    }
}

static void move(uint32_t up)
{
    scan_sig = 0;
    if (v4_ctx() && !v4_f[v4_active]) {
        v4_f[v4_active] = 14652000u;
        freq = 14652000u;
        v4_quiet = 0;
    }
    bump(up);
    retune();
    if (rx_channel())
        draw_status();
}
static void bank_step(void)                         /* Studio key 84: on to the next bank, and say which */
{
    char b[BANK_TXT];
    bank_cycle_step(1);
    bank_save();
    if (scanning && mode == M_CH) {
        scan_list_build();
        if (!scan_list_any())
            scanning = 0;
    }
    bank_note(b);
    if (!in_menu)
        home_draw();
    note(b);
}

static void set_mode(uint32_t m)
{
    uint32_t was_fm_sleep = fm_sleep;
    uint32_t was_grid = disp_mode == DISP_4VFO && mode != M_FM && !in_menu && !scanning;
    entry = nentry = 0;
    scanning = 0;
    rev = 0;
    w4_phase = w4_cnt = w4_hit = w4_hold = 0;
    if (m != M_FM && disp_mode == DISP_4VFO && !wx_alarm)
        v4_enter();
    if (m == M_FM)
        t_bg_stop();                               /* FM broadcast: no background modem listener */
    if (mode == M_FM)
        fm_off();
    mode = m;
    if (m == M_FM) {
        ch_mp = 0;                                 /* FM watch uses the plain receive set-up, not a channel's own mode */
        fm_on();
    } else {
        if (was_fm_sleep)
            rf_wake_word();                        /* leaving FM with the radio chip asleep */
        fm_sleep = 0;
        side_apply();                              /* a channel's tone, code, shift, power and mode follow the side */
        rf_tune();
        t_retuned();                               /* still listening: the modem FIFO starts clean on the new side */
    }
    if (home4())
        draw_home4();
    else if (was_grid && !in_menu)
        home_draw();                               /* clear the grid layout before the standard home screen */
    else
        draw_all();
}

/* ---- flash records ---------------------------------------------------------------------------
   The settings page and the 4VFO page share 16-half-word records in 32-slot append-only pages:
   w[0] magic, w[REC_WORDS - 1] checksum (sum w[0..14] ^ 0xA5A5), other words per page. The register
   sequence is the loader's own (its routines 0x080004A0 erase, 0x08000544 program). */
#define REC_WORDS 16u
#define REC_SLOTS 32u
#define FL_ACR  R32(0x40022000u)
#define FL_KEYR R32(0x40022004u)
#define FL_SR   R32(0x4002200Cu)
#define FL_CR   R32(0x40022010u)
#define FL_AR   R32(0x40022014u)
static uint32_t set_slot, v4_slot;                 /* next append place in each page */
static uint16_t rec_sum(const uint16_t *w)
{
    uint32_t sum = 0;
    for (uint32_t i = 0; i < REC_WORDS - 1u; i++)
        sum += w[i];
    return (uint16_t)(sum ^ 0xA5A5u);
}
static void rec_seal(uint16_t *w)
{
    w[REC_WORDS - 1u] = rec_sum(w);
}
static const uint16_t *rec_at(uint32_t page, uint32_t slot)
{
    return (const uint16_t *)(page + slot * REC_WORDS * 2u);
}
static uint32_t rec_valid(const uint16_t *w, uint16_t magic)
{
    return w[0] == magic && w[REC_WORDS - 1u] == rec_sum(w);
}
static uint32_t rec_blank(const uint16_t *w)
{
    for (uint32_t i = 0; i < REC_WORDS; i++)
        if (w[i] != 0xFFFFu)
            return 0;
    return 1;
}
/* Newest valid record and first place after everything written so far; valid() adds page checks. */
static const uint16_t *rec_scan(uint32_t page, uint32_t (*valid)(const uint16_t *), uint32_t *next)
{
    const uint16_t *w = 0;
    uint32_t n = 0;
    for (uint32_t i = 0; i < REC_SLOTS; i++) {
        const uint16_t *p = rec_at(page, i);
        if (valid(p))
            w = p;
        if (!rec_blank(p))
            n = i + 1u;
    }
    *next = n;
    return w;
}
static uint32_t fl_wait(void)                      /* 1 = finished without an error flag */
{
    for (uint32_t i = 0; i < 0xB0000u; i++) {
        uint32_t st = FL_SR;
        if (!(st & 1u))
            return (st & 0x14u) ? 0 : 1;
    }
    return 0;
}
/* Write w as the next record in slot, erasing the page first when it is full or the place is not
   blank. Shared by both pages; the caller packs w first and interrupts are disabled only here. */
static void rec_store(uint32_t page, uint32_t *slot, const uint16_t *w)
{
    uint32_t acr, ok = 1, pm;
    volatile uint16_t *p;
    __asm__ volatile("mrs %0, primask" : "=r"(pm));
    __asm__ volatile("cpsid i");                  /* no interrupt while the flash is being written */
    acr = FL_ACR;
    FL_ACR = acr & ~0x10u;                        /* as the loader does: no prefetch while flash is written */
    __asm__ volatile("isb");
    if (FL_CR & 0x80u) {
        FL_KEYR = 0x45670123u;
        FL_KEYR = 0xCDEF89ABu;
    }
    FL_SR = 0x35u;
    if (*slot >= REC_SLOTS || !rec_blank(rec_at(page, *slot))) {     /* page full: erase it */
        ok = fl_wait();
        if (ok) {
            FL_CR |= 2u;
            FL_AR = page;
            FL_CR |= 0x40u;
            ok = fl_wait();
            FL_CR &= ~2u;
        }
        *slot = 0;
    }
    p = (volatile uint16_t *)rec_at(page, *slot);
    for (uint32_t i = 0; ok && i < REC_WORDS; i++) {
        if (w[i] == 0xFFFFu)
            continue;                              /* already what an erased place holds */
        ok = fl_wait();
        if (!ok)
            break;
        FL_CR |= 1u;
        p[i] = w[i];
        ok = fl_wait();
        FL_CR &= ~1u;
    }
    FL_CR |= 0x80u;                               /* locked again */
    FL_ACR = acr;
    (*slot)++;
    __asm__ volatile("msr primask, %0" : : "r"(pm));
}

/* ---- saved settings ---------------------------------------------------------------------------
   Kept in the last 1 KB page of the processor's own flash (0x0801FC00), far from the loader (first
   4 KB, write-protected) and beyond anything the loader stores. */
#define SET_PAGE  0x0801FC00u
#define SET_MAGIC 0x5533u
static uint16_t set_saved[REC_WORDS], set_seen[REC_WORDS];
static uint32_t set_quiet, set_writes;
static uint32_t set_valid(const uint16_t *w)
{
    return rec_valid(w, SET_MAGIC);
}

static void set_pack(uint16_t *w)
{
    uint32_t m = mode == M_FM ? before_fm : mode;
    uint32_t sd = (scan_delay <= 5u ? scan_delay : 3u) + 1u;   /* 1..6; 0 in old records means the 3 s default */
    w[0] = SET_MAGIC;
    w[1] = (uint16_t)(sql | (step_i << 4) | (theme << 8) | (ab << 12) | ((vrx >> 5) << 13));
    w[2] = (uint16_t)(m | (other.mode << 4) | ((sd & 3u) << 2) | ((scan_resume & 3u) << 6) | (cid << 8) | (dual << 9) | (big_text << 12) | (gps_keep << 13));   /* bits 2-3 + w[12] bit 15: scan delay + 1; bits 6-7: scan resume; bits 10-11 and 14-15: former TX settings, always 0 */
    w[3] = (uint16_t)((ch & 0x3FFu) | (vfo1 << 10) | (scan_fast << 11) | (set_saved[3] & 0x7000u));   /* 9.9: bit 10 = 1VFO display; 10.4scan: bit 11 = Fast scan; bits 12-14 stay reserved for old settings */
    w[4] = (uint16_t)((other.ch & 0xFFu) | (at_off << 13) | (wide_rx << 14) | ((rxm >> 2) << 15));
    w[5] = (uint16_t)(fm | ((vrx & 31u) << 11));   /* 7.5e: the receive code rides in the spare bits */
    w[6] = (uint16_t)freq;
    w[7] = (uint16_t)(freq >> 16);
    w[8] = (uint16_t)other.freq;
    w[9] = (uint16_t)((other.freq >> 16) | ((other.ch >> 8) << 12) | ((prio >> 8) << 14));
    w[10] = (uint16_t)(tz12 | ((fmw_off ^ 1u) << 5) | ((rxm & 3u) << 6) | ((saver_lv >> 1) << 8) | ((saver_lv & 1u) << 15) | (scan_grp << 9) | (wx_on << 12) | (sq_fac << 13) | ((uint32_t)knob_banks << 14));   /* bits 8 and 15: Saver level (old bit 8 = On maps to Normal) */
    w[11] = (uint16_t)((prio & 0xFFu) | (set_saved[11] & 0xFF00u));   /* old APRS SSID and interval bits kept */
    w[13] = set_saved[13];                         /* old APRS callsign words kept */
    w[14] = set_saved[14];
    w[12] = (uint16_t)((tsq << 8) | (bl_i << 9) | (bt_on << 12) | ((uint32_t)aud_lv << 13) | (((sd >> 2) & 1u) << 15));   /* bits 9-11: light timer; bit 15: top scan-delay bit; low byte (former TX code) is 0 */
    rec_seal(w);
}

/* At start-up: take the newest good record, checking every value before using it. */
static void set_load(void)
{
    uint32_t f, of;
    const uint16_t *w = rec_scan(SET_PAGE, set_valid, &set_slot);
    if (!w)
        return;
    f = w[6] | ((uint32_t)(w[7] & 0xFFFu) << 16);
    of = w[8] | ((uint32_t)(w[9] & 0xFFFu) << 16);
    if ((w[1] & 15u) <= 9u) sql = w[1] & 15u;
    if (((w[1] >> 4) & 15u) < NSTEPS) step_i = (w[1] >> 4) & 15u;
    uint32_t saved_theme = (w[1] >> 8) & 15u;
    if (saved_theme < NTHEME && (saved_theme != 5u || (stu_fl & 1u)))
        theme = saved_theme;
    ab = (w[1] >> 12) & 1u;
    cid = (w[2] >> 8) & 1u;
    knob_banks = (uint8_t)((w[10] >> 14) & 1u);
    dual = (w[2] >> 9) & 1u;
    big_text = (w[2] >> 12) & 1u;
    gps_keep = (w[2] >> 13) & 1u;
    tz12 = w[10] & 31u;                            /* 8.5e: all 32 values are zones now */
    rxm = (w[10] >> 6) & 3u;
    fmw_off = ((w[10] >> 5) & 1u) ^ 1u;            /* 8.5: the bit now means On, so FM watch starts Off (FM sounds cleaner) */
    saver_lv = (((w[10] >> 8) & 1u) << 1) | ((w[10] >> 15) & 1u);   /* old bit 8 = On maps to Normal (2); new bit 15 is the low bit */
    if (((w[10] >> 9) & 7u) <= 4u) scan_grp = (w[10] >> 9) & 7u;
    wx_on = (w[10] >> 12) & 1u;
    sq_fac = (w[10] >> 13) & 1u;
    if (((w[11] & 0xFFu) | ((w[9] >> 14) << 8)) <= NCHAN) prio = (w[11] & 0xFFu) | ((w[9] >> 14) << 8);
    if ((w[12] & 0xFFu) <= 50u + NDCS) {           /* 10.4scan: bit 15 is the top scan-delay bit now */
        uint32_t sd = ((w[2] >> 2) & 3u) | (((w[12] >> 15) & 1u) << 2);
        scan_delay = sd >= 1u && sd <= 6u ? sd - 1u : 3u;   /* 0 in old records: the 3 s default */
        scan_resume = (w[2] >> 6) & 3u;
        if (scan_resume > 2u)
            scan_resume = 0;
        aud_lv = (uint8_t)((w[12] >> 13) & 3u);
        bt_on = (w[12] >> 12) & 1u;
        tsq = (w[12] >> 8) & 1u;
        bl_i = (w[12] >> 9) & 7u;
        if (bl_i > 5u)
            bl_i = 0;
    }
    vfo1 = (w[3] >> 10) & 1u;                      /* 9.9: 0 = 2VFO, 1 = 1VFO; earlier records have 0 here */
    scan_fast = (w[3] >> 11) & 1u;                 /* 10.4scan: 0 = Normal (old records), 1 = Fast */
    if ((w[3] & 0x3FFu) < NCHAN) ch = w[3] & 0x3FFu;
    if (((w[4] & 0xFFu) | (((w[9] >> 12) & 3u) << 8)) < NCHAN) other.ch = (w[4] & 0xFFu) | (((w[9] >> 12) & 3u) << 8);
    at_off = (w[4] >> 13) & 1u;
    wide_rx = (w[4] >> 14) & 1u;
    if (w[4] >> 15) rxm = 4;                       /* USB: the third bit of rxm */
    if ((w[5] & 0x7FFu) >= 875u && (w[5] & 0x7FFu) <= 1080u) fm = w[5] & 0x7FFu;
    vrx = (w[5] >> 11) | (((w[1] >> 13) & 7u) << 5);
    if (vrx > 50u + NDCS)
        vrx = 0;
    if (f >= 1400000u && f < 185000000u) freq = f;
    if (of >= 1400000u && of < 185000000u) other.freq = of;
    mode = (w[2] & 3u) == M_VFO ? M_VFO : M_CH;
    other.mode = ((w[2] >> 4) & 3u) == M_VFO ? M_VFO : M_CH;
    if (mode == M_CH)
        freq = CH(ch).f;
    for (uint32_t i = 0; i < REC_WORDS; i++)
        set_saved[i] = w[i];
}

/* 4VFO state (first version): own flash page 0x0801F800, 32 records of 16 half-words, append-only.
   w[0] magic, w[1] active(0-1) watch(2) display(3-4) version(5-7: 3 now, 1 and 2 accepted), w[2..9] four 28-bit frequencies
   (10 Hz units, 0 = empty), w[10..14] zero, w[15] checksum. The display choice is also kept as
   display + 1 in the offsets page's free word 237, used when the 4VFO page has no valid record. */
#define V4_PAGE   0x0801F800u
#define V4_MAGIC  0x3456u
#define V4_DISP_WORD 237u
#define V4_VER    3u                               /* 1: scan4; 2: scan5; 3: scan6 (4VFO in Channels and VFO) */
static uint32_t v4_okf(uint32_t f)
{
    return f >= 1400000u && f < 185000000u;
}
static uint32_t v4_valid(const uint16_t *w)
{
    uint32_t ver = (w[1] >> 5) & 7u;
    return rec_valid(w, V4_MAGIC) && ver >= 1u && ver <= V4_VER && ((w[1] >> 3) & 3u) <= DISP_4VFO;
}
static void v4_pack(uint16_t *w)
{
    for (uint32_t i = 0; i < REC_WORDS; i++)
        w[i] = 0;
    w[0] = V4_MAGIC;
    w[1] = (uint16_t)((v4_active & 3u) | ((v4_watch & 1u) << 2) | ((disp_mode & 3u) << 3) | (V4_VER << 5));
    for (uint32_t i = 0; i < 4u; i++) {
        w[2u + i * 2u] = (uint16_t)v4_f[i];
        w[3u + i * 2u] = (uint16_t)(v4_f[i] >> 16);
    }
    rec_seal(w);
}
static void v4_load(void)
{
    const uint16_t *w = rec_scan(V4_PAGE, v4_valid, &v4_slot);
    if (w) {
        disp_mode = (w[1] >> 3) & 3u;
        v4_active = w[1] & 3u;
        v4_watch = (w[1] >> 2) & 1u;
        for (uint32_t i = 0; i < 4u; i++) {
            uint32_t f = w[2u + i * 2u] | ((uint32_t)w[3u + i * 2u] << 16);
            v4_f[i] = v4_okf(f) ? f : 0u;
        }
    } else {
        disp_mode = vfo1 ? DISP_1VFO : DISP_2VFO;
        v4_watch = 1u;
        v4_active = 0u;
        v4_f[0] = mode == M_VFO && v4_okf(freq) ? freq : 14652000u;
        v4_f[1] = other.mode == M_VFO && v4_okf(other.freq) ? other.freq : 44600000u;
        v4_f[2] = 0u;
        v4_f[3] = 0u;
        volatile const uint16_t *pg = (volatile const uint16_t *)OF_PAGE;
        if (pg[511] == OF_MAGIC && pg[V4_DISP_WORD] >= 1u && pg[V4_DISP_WORD] <= DISP_4VFO + 1u)
            disp_mode = (uint8_t)(pg[V4_DISP_WORD] - 1u);
    }
    vfo1 = disp_mode == DISP_1VFO ? 1u : 0u;
    v4_quiet = 0;
}

/* Write the current settings as a new record. Touches nothing outside the settings page. */
static void set_save(void)
{
    uint16_t w[REC_WORDS];
    set_pack(w);
    rec_store(SET_PAGE, &set_slot, w);
    set_writes++;
    for (uint32_t i = 0; i < REC_WORDS; i++)      /* whatever happened, do not retry the same values in a loop */
        set_saved[i] = w[i];
}

/* Called once a second: save when something has changed and then stayed the same for five seconds. */
static void set_tick(void)
{
    uint16_t w[REC_WORDS];
    uint32_t same_as_saved = 1, same_as_seen = 1;
    set_pack(w);
    for (uint32_t i = 0; i < REC_WORDS; i++) {
        if (w[i] != set_saved[i]) same_as_saved = 0;
        if (w[i] != set_seen[i]) same_as_seen = 0;
        set_seen[i] = w[i];
    }
    if (same_as_saved || !same_as_seen || scanning) {
        set_quiet = 0;
        return;
    }
    if (++set_quiet >= 2u) {                       /* 8.5: two quiet seconds (was five): the power switch cuts the
                                                      battery at once, so a channel picked just before was lost */
        set_quiet = 0;
        set_save();
    }
}
/* 8.5: write the settings now if they differ from what is in flash (leaving Settings). Thanks to lalcaraz. */
static void set_flush(void)
{
    uint16_t w[REC_WORDS];
    set_pack(w);
    for (uint32_t i = 0; i < REC_WORDS; i++)
        if (w[i] != set_saved[i]) {
            set_save();
            set_quiet = 0;
            return;
        }
}

static uint32_t v4_same_saved(const uint16_t *w)
{
    if (!v4_slot)
        return 0;
    const uint16_t *p = rec_at(V4_PAGE, v4_slot - 1u);
    for (uint32_t i = 0; i < REC_WORDS; i++)
        if (p[i] != w[i])
            return 0;
    return 1;
}
static void v4_save(void)
{
    uint16_t w[REC_WORDS];
    v4_pack(w);
    rec_store(V4_PAGE, &v4_slot, w);
}
static void v4_tick(void)
{
    uint16_t w[REC_WORDS];
    if (scanning || w4_phase || wx_ph) {
        v4_quiet = 0;
        return;
    }
    v4_pack(w);
    if (v4_same_saved(w)) {
        v4_quiet = 0;
        return;
    }
    if (v4_quiet) {
        v4_quiet = 0;
        v4_save();
    } else
        v4_quiet = 1;
}
static void v4_flush(void)
{
    uint16_t w[REC_WORDS];
    v4_pack(w);
    if (!v4_same_saved(w)) {
        v4_save();
        v4_quiet = 0;
    }
}

static void v4_enter(void)
{
    w4_phase = w4_cnt = w4_hit = w4_hold = 0;
    w4_next = v4_active;
    freq = v4_f[v4_active] ? v4_f[v4_active] : 14652000u;
}
static void v4_cycle(void)
{
    if (!v4_ctx())
        return;
    scanning = 0;
    entry = nentry = 0;
    w4_phase = w4_cnt = w4_hit = w4_hold = 0;
    v4_active = (v4_active + 1u) & 3u;
    w4_next = v4_active;
    freq = v4_f[v4_active] ? v4_f[v4_active] : 14652000u;
    rev = 0;
    sq_note = 0;
    side_apply();
    rf_tune();
    t_retuned();
    hi = lo = 0;
    v4_quiet = 0;
    if (!in_menu)
        home_draw();
}
static void v4_rehome(void)                        /* back on the active 4VFO slot after a Channels tool or scan */
{
    if (disp_mode != DISP_4VFO || mode != M_CH || in_menu || scanning || wx_alarm)
        return;
    uint32_t f = v4_f[v4_active] ? v4_f[v4_active] : 14652000u;
    if (freq == f || (rp_f && rp_f == freq))
        return;
    w4_phase = w4_cnt = w4_hit = w4_hold = 0;
    w4_next = v4_active;
    freq = f;
    rev = 0;
    entry = nentry = 0;
    sq_note = 0;
    side_apply();
    rf_tune();
    t_retuned();
    hi = lo = 0;
}
static void v4_cancel_look(void);
static void v4_watch_toggle(void)
{
    if (v4_ctx()) {
        if (w4_phase)
            v4_cancel_look();
        w4_cnt = w4_hit = w4_hold = 0;
        w4_next = v4_active;
        v4_watch ^= 1u;
        v4_quiet = 0;
        home_draw();
        note(v4_watch ? "Watch on" : "Watch off");
    } else {
        dual ^= 1u;
        dw_phase = dw_cnt = dw_hold = 0;
        home_draw();
        note(dual ? "Dual watch on" : "Dual watch off");
    }
}
static void v4_disp_set(uint32_t m)
{
    uint32_t was_mode = mode, was_disp = disp_mode;
    if (m > DISP_4VFO)
        m = DISP_2VFO;
    if (m == disp_mode)
        return;
    if (disp_mode == DISP_4VFO && mode != M_FM) {  /* leaving the 4VFO grid in Channels or VFO */
        w4_phase = w4_cnt = w4_hit = w4_hold = 0;
        sq_note = 0;
    }
    disp_mode = m;
    vfo1 = m == DISP_1VFO ? 1u : 0u;
    if (m == DISP_4VFO) {
        if (mode == M_FM)
            set_mode(M_VFO);                       /* FM has its own screen: leave it so the grid shows */
        else {
            scanning = 0;                          /* show the grid at once if a scan was running */
            v4_enter();
            side_apply();
            rf_tune();
            t_retuned();
        }
    } else if (was_disp == DISP_4VFO && mode == M_CH) {
        side_apply();                              /* back from the grid: the selected channel again */
        rf_tune();
        t_retuned();
    }
    v4_quiet = 0;
    hi = lo = 0;
    if (mode != was_mode)
        set_flush();                               /* save the new mode before the 4VFO record */
    v4_flush();
    of_put(V4_DISP_WORD, m + 1u);
}
static uint32_t v4_next_target(uint32_t *out)
{
    for (uint32_t k = 1u; k <= 4u; k++) {
        uint32_t s = (w4_next + k) & 3u;
        if (s == v4_active || !v4_f[s])
            continue;
        if (v4_f[v4_active] && v4_f[s] == v4_f[v4_active])
            continue;
        *out = s;
        return 1;
    }
    return 0;
}
static void v4_promote(uint32_t i)
{
    if (i >= 4u || !v4_f[i])
        return;
    w4_phase = 0;
    w4_cnt = w4_hit = 0;
    w4_hold = 150;
    w4_next = i;
    v4_active = i;
    freq = v4_f[i];
    rev = 0;
    entry = nentry = 0;
    sq_note = 0;
    side_apply();
    rf_tune();
    t_retuned();
    hi = lo = 0;
    v4_quiet = 0;
}
static void v4_cancel_look(void)
{
    if (!w4_phase)
        return;
    uint32_t prev = w4_next;
    w4_phase = 0;
    w4_cnt = w4_hit = 0;
    rf_hop(rxf());
    if (sq_fac)
        sq_set(rxf());
    hi = lo = 0;
    t_retuned();
    if (home4()) {
        draw_home4_tile(prev);
        draw_home4_tile(v4_active);
    }
}
static void watch_cancel_look(void)
{
    if (!dw_phase || in_menu)                    /* SCR_HOME is 0 */
        return;
    if (v4_ctx())
        v4_cancel_look();
    else {
        dw_phase = 0;
        rf_hop(rxf());
        if (sq_fac)
            sq_set(rxf());
        hi = lo = 0;
        t_retuned();
    }
}

static void ab_switch(void);
/* ---- tools: spectrum and scanner ---------------------------------------------------------------- */
enum { SCR_HOME, SCR_MENU, SCR_SPEC, SCR_APPS, SCR_GPS, SCR_RANGE, SCR_FLAP, SCR_SNAKE, SCR_TEXT, SCR_TET, SCR_DTMF, SCR_PAC, SCR_SAT, SCR_OFFS, SCR_RPT, SCR_HW, SCR_FC, SCR_CLK, SCR_TOOLS, SCR_LOG, SCR_CW, SCR_REG, SCR_CHK, SCR_CHM, SCR_PAGER, SCR_BRI, SCR_MOFF, SCR_DIAG, SCR_CC, SCR_FMSV };   /* values of in_menu: which screen is up */
static void set_mode(uint32_t m);
static void home_draw(void);
static void move(uint32_t up);
#define SP_BINS 110u
#define SP_X    10u
#define SP_TOP  96u
#define SP_H    72u
#define WF_Y    (SP_TOP + SP_H + 10u)
#define WF_H    48u
static uint32_t sp_center, sp_best, sp_best_f, sp_peak, sp_peak_rssi, sp_home;
static uint8_t sp_i, sp_wait, sp_step, sp_sonde;

static void tool_bar(const char *title)
{
    lcd_clear();
    lcd_rect(0, 0, WIDTH, 28, C_BAR);
    lcd_rect(0, 28, WIDTH, 1, C_SEG);
    text_c(&F_MED, 3, title, theme == THEME_AU_LIGHT ? 0xFFFFu : C_TEXT, C_BAR);
}

/* "146.520 MHz" at the given place */
static void freq_line(uint32_t f, uint32_t y, uint32_t color)
{
    uint32_t r, mhz = udiv(f, 100000, &r);
    ln_clear(16);
    ln_num(0, mhz, 3, ' ');
    ln[3] = '.';
    ln_num(4, udiv(r, 10, &r), 4, '0');
    ln_str(9, "MHz");
    text(&F_MED, 10, y, ln, color, C_BG);
}

static void dbm_text(uint32_t at, uint32_t level)        /* "-103 dBm" into ln; level is the corrected reading */
{
    uint32_t half = level >> 1;
    if (half < 160u) {
        ln[at] = '-';
        ln_num(at + 1, 160u - half, 3, ' ');
    } else
        ln_num(at + 1, half - 160u, 3, ' ');
    ln_str(at + 5, "dBm");
}

static void rf_hop(uint32_t f)                     /* quick retune for the sweep: frequency only */
{
    rf_write(0x30, 0x0000);
    rf_freq(f);
    if (!cp4819)
        rf_write(0x30, 0x0200);
    rf_write(0x30, 0xBFF1);
    R32(GPIOC + BRR) = RX_A | RX_B | TX_A | TX_B;
    R32(GPIOC + BSRR) = f < 30000000u ? RX_A : RX_B;
}

static uint32_t sp_freq(uint32_t i)
{
    return sp_center + i * steps[sp_step] - (SP_BINS / 2u) * steps[sp_step];
}

static void spec_static(void)
{
    tool_bar(sp_sonde ? "BALLOON FINDER" : "SPECTRUM");
    freq_line(sp_center, 34, C_CYAN);
    ln_clear(24);
    ln_str(0, sp_step == 0 ? "5 kHz" : sp_step == 1 ? "12.5 kHz" : "25 kHz");
    ln_str(9, "per bar");
    text(&F_SML, 10, 60, ln, C_DIM, C_BG);
    lcd_rect(SP_X + SP_BINS, SP_TOP + SP_H + 2, 1, 6, C_TEXT);      /* centre mark */
    hint(10, 278, "up/down: move  P1 P2: width");
    hint(10, 296, "OK: tune to peak  back: exit");
    sp_i = 0;
    sp_wait = 0;
    sp_best = 0;
    rf_hop(sp_freq(0));
}

/* sonde = 1: the weather-balloon band, centred on 403 MHz with 25 kHz bars (401.6 to 404.4 MHz;
   up/down moves through the rest of 400-406). */
static void spec_open(uint32_t sonde)
{
    t_bg_stop();                                   /* the sweep takes the radio chip: normal set-up back first */
    if (mode == M_FM)
        set_mode(before_fm);
    scanning = 0;
    if (is_open)
        squelch(0);                                /* silent while sweeping */
    in_menu = SCR_SPEC;
    sp_home = freq;
    sp_sonde = sonde;
    sp_center = sonde ? 40300000u : freq;
    sp_step = sonde ? 3u : step_i;
    sp_peak = 0;
    spec_static();
}

/* Called every 2 ms: one bar every 8 ms, 110 bars a sweep. */
static void spec_step(void)
{
    uint32_t r, h, d;
    if (++sp_wait < 4u)
        return;
    sp_wait = 0;
    r = s_meter_value(rf_read(0x67) & 0x1FFu);     /* 10.4scan: corrected S-meter scale: S1 = 38, S9 = 134, S9+40 = 214 */
    d = r > 38u ? r - 38u : 0;                     /* 10.4scan: bars start at the S1 floor: S9 at half height, S9+40 near the top */
    h = (d * 3u) >> 3;
    if (h > SP_H) h = SP_H;
    lcd_rect(SP_X + sp_i * 2u, SP_TOP, 2, SP_H - h, C_BG);
    lcd_rect(SP_X + sp_i * 2u, SP_TOP + SP_H - h, 2, h, h > 36u ? C_RED : C_ACCENT);
    {                                              /* the waterfall (8.1): one row a sweep, dark blue to red */
        uint32_t v = (d * 3u) >> 2, c;
        if (v > 127u) v = 127u;
        c = v < 32u ? v : v < 64u ? (((v - 32u) * 2u) << 5) | 31u : v < 96u ? ((v - 64u) << 11) | (63u << 5) | (31u - (v - 64u))
          : (31u << 11) | ((63u - (v - 96u) * 2u) << 5);
        lcd_rect(SP_X + sp_i * 2u, WF_Y + wf_row, 2, 1, c);
    }
    if (r > sp_best) {
        sp_best = r;
        sp_best_f = sp_freq(sp_i);
    }
    if (++sp_i >= SP_BINS) {                       /* sweep done: show its strongest bar */
        sp_i = 0;
        wf_row = (uint8_t)(wf_row + 1u < WF_H ? wf_row + 1u : 0);
        lcd_rect(SP_X, WF_Y + wf_row, SP_BINS * 2u, 1, C_TEXT);     /* where the next row goes */
        sp_peak = sp_best_f;
        sp_peak_rssi = sp_best;
        sp_best = 0;
        freq_line(sp_peak, 232, C_TEXT);
        ln_clear(12);
        dbm_text(0, sp_peak_rssi);
        text(&F_MED, 140, 254, ln, C_DIM, C_BG);
        text(&F_MED, 10, 254, "strongest", C_DIM, C_BG);
    }
    rf_hop(sp_freq(sp_i));
}

/* Leave a tool (or the menu) for the home screen. */
static void hw_release(void);
static void hl_close(void);
static void tool_close(void)
{
    if (in_menu == SCR_MOFF)
        of_put(SMTR_WORD, meter_offset_db + 1u);
    if (in_menu == SCR_HW)
        hw_release();
    if (in_menu == SCR_LOG)
        hl_close();
    if (in_menu == SCR_FC || in_menu == SCR_CC) {
        rf_write(0x32, 0x0244);                    /* the chip's frequency counter off */
        rf_tune();                                 /* 8.5: and the receive path back to the band tuned */
    }
    if ((in_menu == SCR_GPS || in_menu == SCR_SAT || in_menu == SCR_RPT) && !gps_keep)
        gps_stop();
    if (in_menu == SCR_SPEC || in_menu == SCR_RANGE) {
        freq = sp_home;
        rf_tune();
    }
    home_draw();
}

static void tool_key(uint32_t k, uint32_t back, uint32_t ok, uint32_t up, uint32_t down, uint32_t p1, uint32_t p2)
{
    if (k == back) {
        tool_close();
        return;
    }
    if (k == up || k == down) {                    /* spectrum: shift by a quarter of the width */
        uint32_t d = (SP_BINS / 4u) * steps[sp_step];
        if (k == up && sp_center + d < 59000000u) sp_center += d;
        if (k == down && sp_center > 11000000u + d) sp_center -= d;
        spec_static();
    } else if (k == p1 || k == p2) {
        sp_step = k == p2 ? (sp_step + 1u < NSTEPS ? sp_step + 1 : NSTEPS - 1u) : (sp_step ? sp_step - 1 : 0);
        spec_static();
    } else if (k == ok && sp_peak) {               /* go and listen to the strongest bar, in VFO */
        sp_home = sp_peak;
        in_menu = SCR_HOME;
        freq = sp_peak;
        set_mode(M_VFO);
        home_draw();
    }
}

/* ---- menu ------------------------------------------------------------------------------------ */
enum { MI_BT, MI_MODE, MI_DISP, MI_OFFS, MI_SQL, MI_STEP, MI_DEMOD, MI_FMW, MI_MON, MI_SIZE, MI_COLOR, MI_GPS, MI_TZ, MI_SAVER, MI_CLOSE, MI_CTCSS, MI_DCS, MI_BL, MI_SCAN, MI_BANKS, MI_DELAY, MI_RESUME, MI_SPEED, MI_SKIPS, MI_WX, MI_SQT, MI_CID, MI_WIDE, MI_AUDIO, MI_CHIP, MI_SOUND, MI_KNOB, MI_BEEP, MI_DCSI, MI_BRI, MI_SMTR, MI_BOOT, MI_COUNT };
#define MI_N ((stu_fl & 0x7Fu) ? (uint32_t)MI_COUNT : (uint32_t)MI_BOOT)   /* 8.5e: Start-up shows only while there is a Studio screen to remove */
#define MENU_ROWS 5u
#define MENU_Y 56u
#define MENU_H 48u
static void draw_icon(uint32_t i, uint32_t x, uint32_t y, uint32_t fg, uint32_t bg);
static void set_mode(uint32_t m);
static uint32_t bt_sub, bt_si, bn_top;             /* a Settings subpage (1 Bluetooth, 2/3 CTCSS/DCS, 4 Banks) is up; its row */

/* a row's value, right-aligned to `right`, never over the label (which ends before `left`): smaller, then cut */
static void row_val(uint32_t left, uint32_t right, uint32_t y, const char *v, uint32_t fg, uint32_t bg)
{
    char t[20];
    uint32_t n = slen(v), m;
    if (right >= left + n * 11u) {
        text(&F_MED, right - n * 11u, y, v, fg, bg);
        return;
    }
    m = right > left ? (right - left) >> 3 : 0;
    if (n > m) n = m;
    if (n > 19u) n = 19u;
    for (uint32_t i = 0; i < n; i++)
        t[i] = v[i];
    t[n] = 0;
    text(&F_S8, right - n * 8u, y + 3u, t, fg, bg);
}

/* A Settings row painted in place: the card everywhere but where its text goes (text() paints its
   own background), and the icon box together with its mark, so nothing is blanked first and the
   rows don't flash while the list scrolls. g: icon (255 = Bluetooth mark), ic: box colour. */
static uint32_t icon_px(uint32_t g, uint32_t r, uint32_t c);
static void menu_paint(uint32_t g, uint32_t ic, uint32_t my, uint32_t lx1, uint32_t vx0, uint32_t vx1, uint32_t vy0, uint32_t vy1, uint32_t bg)
{
    uint32_t ty0 = my + 13u, ty1 = ty0 + F_MED.h;
    for (uint32_t k = 0; k < 42u; k++) {           /* rcard(20, my + 3, 200, 42) minus the holes */
        uint32_t y = my + 3u + k, c = k < 9u ? cut12[k] : k > 32u ? cut12[41u - k] : 0u, x = 20u + c, n = 0, hx[8];
        if (y >= my + 11u && y < my + 37u)
            hx[n++] = 28u, hx[n++] = 54u;          /* icon box */
        if (y >= ty0 && y < ty1)
            hx[n++] = 62u, hx[n++] = lx1;          /* label */
        if (y >= vy0 && y < vy1 && vx1 > vx0)
            hx[n++] = vx0, hx[n++] = vx1;          /* value */
        if (y >= ty0 && y < ty1)
            hx[n++] = 202u, hx[n++] = 202u + F_MED.w;   /* ">" */
        for (uint32_t h = 0; h < n; h += 2u) {
            if (hx[h] > x)
                lcd_rect(x, y, hx[h] - x, 1, bg);
            x = hx[h + 1u];
        }
        if (220u - c > x)
            lcd_rect(x, y, 220u - c - x, 1, bg);
    }
    for (uint32_t j = 0; j < 26u; j++) {           /* rbox(28, my + 11, 26, 26) with its mark */
        uint32_t y = my + 11u + j, c = j < 6u ? cut8[j] : j > 19u ? cut8[25u - j] : 0u, x = 28u + c;
        if (c) {
            lcd_rect(28, y, c, 1, bg);
            lcd_rect(54u - c, y, c, 1, bg);
        }
        while (x < 54u - c) {
            uint32_t on = icon_px(g, j, x - 28u), e = x + 1u;
            while (e < 54u - c && icon_px(g, j, e - 28u) == on)
                e++;
            lcd_rect(x, y, e - x, 1, on ? C_TEXT : ic);
            x = e;
        }
    }
}

static void menu_row(uint32_t i)
{
    static const char *const label[MI_COUNT] = { "Bluetooth", "Mode", "Display", "Offset", "Squelch", "Step", "Modulation", "FM watch", "Monitor", "Size", "Colour", "GPS", "Zone", "Saver", "Prio", "CTCSS", "DCS", "Light", "Scan", "Banks", "Delay", "Resume", "Speed", "Skips", "WX alert", "Sq", "Caller ID", "Wide RX", "Audio", "Chip", "Sound", "Top knob", "Beep", "DCS inv", "Brightness", "S-meter", "Start-up" };
    static const char *const color[] = { "Cyan", "Green", "Yellow", "White", "Blue", "Studio", "AU Light" };
    static const uint16_t ico[MI_COUNT] = { C_BLUE, C_BLUE, C_CYAN, C_ORNG, C_BLUE, C_GREEN, C_RED, C_BLUE, C_DIM, C_PURP, C_ORNG, C_BLUE, C_GREEN, C_GREEN, C_RED, C_PURP, C_PURP, C_PURP, C_GREEN, C_CYAN, C_GREEN, C_GREEN, C_CYAN, C_DIM, C_RED, C_BLUE, C_ORNG, C_CYAN, C_RED, C_CYAN, C_GREEN, C_BLUE, C_GREEN, C_PURP, C_YEL, C_YEL, C_PURP };
    static const uint8_t glyph[MI_COUNT] = { 0, 0, 5, 5, 1, 5, 6, 6, 3, 5, 14, 7, 2, 13, 10, 12, 12, 13, 5, 5, 5, 5, 5, 10, 6, 1, 0, 6, 0, 6, 11, 5, 11, 12, 13, 5, 0 };   /* 9.2: the four game marks are gone from the icon set */
    uint32_t sel = i == menu_i, bg = sel ? C_SELR : C_TILE, n = 0;
    const char *v = "";
    char num[10] = { 0 };
    uint32_t my = MENU_Y + (i - menu_top) * MENU_H;
    if (i < menu_top || i >= menu_top + MENU_ROWS)
        return;
    switch (i) {
    case MI_MODE:  v = mode == M_CH ? "Channels" : mode == M_VFO ? "VFO" : "FM radio"; break;
    case MI_DISP:  v = disp_mode == DISP_4VFO ? "4VFO" : vfo1 ? "1VFO" : "2VFO"; break;
    case MI_SQL:   num[0] = (char)('0' + sql); v = num; break;
    case MI_STEP:  v = step_name[step_i]; break;
    case MI_DEMOD: { static const char *const rn[5] = { "Auto", "Wide FM", "Narrow FM", "AM", "USB" }; v = rn[rxm < 5u ? rxm : 0]; break; }
    case MI_MON:   v = mon ? "On" : "Off"; break;
    case MI_FMW:   v = fmw_off ? "Off" : "On"; break;
    case MI_SIZE:  v = big_text ? "Large" : "Normal"; break;
    case MI_COLOR: v = color[theme]; break;
    case MI_GPS:
        v = gps_keep ? "Always" : "App only";
        break;
    case MI_TZ:
        if (tz12 >= 2u && tz12 <= 7u) {           /* US zones by name: PST, PDT (switches by itself) ... */
            static const char zn[6][3] = { "H", "AK", "P", "M", "C", "E" };
            num[0] = zn[tz12 - 2u][0];
            n = zn[tz12 - 2u][1] ? 2u : 1u;
            if (n == 2u) num[1] = zn[tz12 - 2u][1];
            num[n] = us_dst() ? 'D' : 'S';
            num[n + 1u] = 'T';
            n = 0;
            v = num;
            break;
        }
        if (tz12 == 27u) {                         /* 8.5e: Newfoundland */
            num[0] = 'N'; num[1] = us_dst() ? 'D' : 'S'; num[2] = 'T'; num[3] = 0;
            v = num;
            break;
        }
        if (tz12 > 27u) {                          /* 8.5e: "UTC+5:30" */
            uint32_t a = tz_min() - 720u, r, hh = udiv(a, 60, &r);
            num[0] = 'U'; num[1] = 'T'; num[2] = 'C'; num[3] = '+';
            num[4] = (char)('0' + hh);
            num[5] = ':'; num[6] = '3'; num[7] = '0'; num[8] = 0;
            v = num;
            break;
        }
        {                                          /* else "UTC-08" */
        uint32_t a = tz12 < 12u ? 12u - tz12 : tz12 - 12u, r, q = udiv(a, 10, &r);
        num[0] = 'U'; num[1] = 'T'; num[2] = 'C';
        num[3] = tz12 < 12u ? '-' : '+';
        num[4] = (char)('0' + q);
        num[5] = (char)('0' + r);
        v = num;
        break;
    }
    case MI_SAVER: { static const char *const sn[4] = { "Off", "Light", "Normal", "Deep" }; v = sn[saver_lv & 3u]; break; }
    case MI_SCAN: { static const char *const gn[5] = { "All", "Ham", "GMRS", "Air", "Other" }; v = gn[scan_grp]; break; }
    case MI_BANKS:
        if (!bank_sel)
            v = "All";
        else if (bank_count() == 1u) {
            bank_name(num, bank_first());
            v = num;
        } else {
            uint32_t n = bank_count(), r = 0, q = udiv(n, 10, &r);
            num[0] = (char)('0' + q);
            num[1] = (char)('0' + r);
            num[2] = ' '; num[3] = 'b'; num[4] = 'a'; num[5] = 'n'; num[6] = 'k'; num[7] = 's'; num[8] = 0;
            v = q ? num : num + 1;
        }
        break;
    case MI_DELAY: { static const char *const dn[6] = { "Off", "1 s", "2 s", "3 s", "4 s", "5 s" }; v = dn[scan_delay]; break; }
    case MI_RESUME: { static const char *const rn[3] = { "Normal", "Carrier", "Time" }; v = rn[scan_resume]; break; }
    case MI_SPEED: v = scan_fast ? "Fast" : "Normal"; break;
    case MI_SKIPS: {                               /* channels marked on the radio or locked out; OK clears both */
        uint32_t c = 0, r;
        for (uint32_t k = 0; k < NCHAN; k++)
            c += sk_get(k) || tsk_get(k);
        if (c) {
            num[0] = (char)('0' + udiv(c, 1000, &r));
            num[1] = (char)('0' + udiv(r, 100, &r));
            num[2] = (char)('0' + udiv(r, 10, &r));
            num[3] = (char)('0' + r);
            v = num[0] != '0' ? num : num[1] != '0' ? num + 1 : num[2] != '0' ? num + 2 : num + 3;
        } else
            v = "None";
        break;
    }
    case MI_WX:    v = wx_on ? "On" : "Off"; break;
    case MI_SQT:   v = sq_fac ? "Factory" : "Classic"; break;
    case MI_CID:   v = cid ? "MDC" : "Off"; break;
    case MI_BEEP:  v = beep_m & 1u ? "On" : "Off"; break;
    case MI_DCSI:  v = dcs_inv ? "Invert" : "Normal"; break;   /* 9.0b: both ways (receive too) */
    case MI_WIDE:  v = wide_rx ? "On" : "Off"; break;
    case MI_CHIP:  v = !chip_id19 ? "Auto 4829" : chip_set ? "As in 8.4" : "Auto 4819"; break;
    case MI_KNOB: v = knob_banks ? "Banks" : "Channels"; break;
    case MI_BRI:   { uint32_t r, p = BRI_PCT, t = udiv(p, 10, &r), k = 0;
                     if (p >= 100u) { v = "100%"; break; }
                     if (t) num[k++] = (char)('0' + t);
                     num[k++] = (char)('0' + r); num[k++] = '%'; num[k] = 0; v = num; break; }
    case MI_SMTR:  { uint32_t d = meter_offset_db, r, t = udiv(d, 10, &r), k = 0;
                     if (t) num[k++] = (char)('0' + t);
                     num[k++] = (char)('0' + r);
                     num[k++] = ' '; num[k++] = 'd'; num[k++] = 'B'; num[k] = 0; v = num; break; }
    case MI_BOOT:  v = boot_ask ? "Press again" : (stu_fl & 0x7Fu) ? "Studio" : "WaveX"; break;
    case MI_SOUND: v = snd_wx ? "Classic" : "Clear"; break;
    case MI_AUDIO: { static const char *const an[3] = { "Normal", "Low", "High" }; v = an[aud_lv < 3u ? aud_lv : 0]; break; }
    case MI_CLOSE:
        if (prio && prio <= NCHAN) {   /* first 7 letters */
            for (n = 0; n < 7u && CH(prio - 1u).name[n]; n++)
                num[n] = CH(prio - 1u).name[n];
            n = 0;
            v = num;
        } else
            v = "Off";
        break;
    case MI_CTCSS: v = vrx && vrx <= 50u ? "On" : "Off"; break;
    case MI_DCS:   v = vrx > 50u ? "On" : "Off"; break;
    case MI_BT:    v = bt_on ? "On" : "Off"; break;
    case MI_OFFS: {                                /* the channel's own, or the VFO's */
        static char b[10];
        uint32_t m = mode == M_FM ? before_fm : mode;
        of_fmt(b, m == M_CH ? ch_shift(ch) : vfo_shift());
        v = b;
        break;
    }
    case MI_BL:    { static const char *const bn[6] = { "30 s", "60 s", "Always", "15 s", "5 s", "10 s" }; v = bn[bl_i < 6u ? bl_i : 0]; break; }
    default: break;
    }
    {                                              /* where row_val will put the value */
        uint32_t ln = slen(label[i]), left = 68u + ln * 11u, vn = slen(v), vx0, vy0 = my + 13u, vy1;
        if (196u >= left + vn * 11u)
            vx0 = 196u - vn * 11u, vy1 = vy0 + F_MED.h;
        else {
            uint32_t m = (196u - left) >> 3;
            if (vn > m) vn = m;
            if (vn > 19u) vn = 19u;
            vx0 = 196u - vn * 8u, vy0 += 3u, vy1 = vy0 + F_S8.h;
        }
        menu_paint(i == MI_BT ? 255u : glyph[i], ico[i], my, 62u + ln * F_MED.w, vx0, 196u, vy0, vy1, bg);   /* the real Bluetooth mark, twice size */
    }
    if (i + 1u < menu_top + MENU_ROWS)
        lcd_rect(62, my + MENU_H - 1u, 162, 1, C_SEG);
    text(&F_MED, 62, my + 13u, label[i], C_TEXT, bg);
    row_val(68u + slen(label[i]) * 11u, 196, my + 13u, v, i == MI_BT && bt_link ? C_BLUE : C_TEXT, bg);   /* blue: paired */
    text(&F_MED, 202, my + 13u, ">", C_DIM, bg);
}

/* Settings > Bluetooth: on/off, what it is doing, the name the computer sees, the chip check */
#define BT_ROWS 4u
static void bt_prow(uint32_t i)
{
    static const char *const lab[BT_ROWS] = { "Bluetooth", "Status", "Name", "Chip check" };
    uint32_t sel = i == bt_si, bg = sel ? C_SELR : C_TILE, my = MENU_Y + i * MENU_H, fg = C_DIM;
    const char *v = "";
    if (i == 0u)
        v = bt_on ? "On" : "Off", fg = C_TEXT;
    else if (i == 1u)
        v = !bt_on ? "Off" : bt_link ? "Paired" : "Searching", fg = bt_link && bt_on ? C_BLUE : C_DIM;
    else if (i == 2u)
        v = bt_name[0] ? bt_name : "Unknown";
    rcard(20, my + 3u, 200, 42, bg);
    if (i + 1u < BT_ROWS)
        lcd_rect(30, my + MENU_H - 1u, 194, 1, C_SEG);
    text(&F_MED, 32, my + 13u, lab[i], C_TEXT, bg);
    if (i == 0u || i == 3u) {                      /* rows that do something: value and a chevron */
        row_val(38u + slen(lab[i]) * 11u, 196, my + 13u, v, fg, bg);
        text(&F_MED, 202, my + 13u, ">", C_DIM, bg);
    } else
        row_val(38u + slen(lab[i]) * 11u, 212, my + 13u, v, fg, bg);
}
static void bt_page_draw(void)
{
    lcd_clear();
    status_top(0);
    text_c(&F_MED, 26, "Bluetooth", C_TEXT, C_BG);
    rcard(16, MENU_Y, 208, BT_ROWS * MENU_H, C_TILE);
    for (uint32_t i = 0; i < BT_ROWS; i++)
        bt_prow(i);
    if (bt_link) {
        ln_clear(26);
        if (bt_ok < 2u)
            ln_str(0, "Matching speed...");
        else {
            ln_str(0, "Link speed ");
            ln_num(11, (uint32_t)bt_baud[bt_bi] * 100u, bt_baud[bt_bi] >= 1000u ? 6u : bt_baud[bt_bi] >= 100u ? 5u : 4u, ' ');
        }
        text_c(&F_S8, 262, ln, bt_ok < 2u ? C_ORNG : C_GREEN, C_BG);
    } else
        text_c(&F_S8, 262, "Up/Down: pick   OK: change", C_DIM, C_BG);
    text_c(&F_S8, 280, "back: Settings", C_DIM, C_BG);
}

/* Settings > CTCSS and Settings > DCS (7.5e): what the VFO listens for (bt_sub 2 = CTCSS, 3 = DCS). The
   squelch opens only for that tone or code. One sub-audible signal: a tone replaces a code and a code a tone.
   Channels keep their own codes; "Ch squelch" says whether they listen for them. # = Off, digits type a value. */
#define TN_ROWS 3u
static const char *tn_str(char *num, uint32_t v, uint32_t dcs)
{
    if (dcs ? (v <= 50u || v > 50u + NDCS) : (!v || v > 50u))
        return "Off";
    if (dcs) {
        uint32_t c = dcs_codes[v - 51u];
        num[0] = 'D';
        num[1] = (char)('0' + ((c >> 6) & 7u));
        num[2] = (char)('0' + ((c >> 3) & 7u));
        num[3] = (char)('0' + (c & 7u));
        num[4] = dcs_inv ? 'I' : 'N';              /* 9.0b: the polarity, * switches it */
    } else {
        uint32_t r, hz = udiv(tone_regs[v - 1u][0], 10, &r), q = udiv(hz, 100, &hz);
        num[0] = q ? (char)('0' + q) : ' ';
        num[1] = (char)('0' + udiv(hz, 10, &hz));
        num[2] = (char)('0' + hz);
        num[3] = '.';
        num[4] = (char)('0' + r);
    }
    return num;
}
static void tn_prow(uint32_t i)
{
    static const char *const lab[TN_ROWS] = { "Receive", "Ch squelch", "Auto detect" };
    uint32_t sel = i == bt_si, bg = sel ? C_SELR : C_TILE, my = MENU_Y + i * MENU_H, dcs = bt_sub == 3u;
    char num[10] = { 0 };
    const char *v = i == 0u ? tn_str(num, vrx, dcs) : (i == 1u ? tsq : !at_off) ? "On" : "Off";
    rcard(20, my + 3u, 200, 42, bg);
    if (i + 1u < TN_ROWS)
        lcd_rect(30, my + MENU_H - 1u, 194, 1, C_SEG);
    text(&F_MED, 32, my + 13u, lab[i], C_TEXT, bg);
    row_val(38u + slen(lab[i]) * 11u, 196, my + 13u, v, C_TEXT, bg);
    text(&F_MED, 202, my + 13u, ">", C_DIM, bg);
}
static void tn_page_draw(void)
{
    lcd_clear();
    status_top(0);
    text_c(&F_MED, 26, bt_sub == 3u ? "DCS" : "CTCSS", C_TEXT, C_BG);
    rcard(16, MENU_Y, 208, TN_ROWS * MENU_H, C_TILE);
    for (uint32_t i = 0; i < TN_ROWS; i++)
        tn_prow(i);
    text_c(&F_S8, 256, "OK P1 P2: change   #: Off", C_DIM, C_BG);
    text_c(&F_S8, 272, bt_sub == 3u ? "type: 0 2 3   *: N or I" : "or type it: 8 8 5, 1 0 0 0", C_DIM, C_BG);
    text_c(&F_S8, 290, mode == M_CH ? "VFO only" : "back: Settings", C_DIM, C_BG);
}

/* Settings > Banks (10.4scan): choose the banks the scan visits and name them. Up/Down picks a bank,
   OK/P1/P2 turns it on or off, * types its name, # turns all off (scan all channels). The mask is kept
   in the offsets page, BANK_WORD; the names from BANK_NAME_WORD. */
#define BN_ROWS 5u
static uint8_t bn_ren, bn_n, bn_123, bn_tap;
static char bn_t[BANK_NLEN + 1];
static uint32_t bn_at;
static void bn_name_draw(void)
{
    char nm[BANK_TXT];
    bank_name(nm, bt_si + 1u);
    lcd_clear();
    status_top(0);
    text_c(&F_MED, 26, "Bank name", C_TEXT, C_BG);
    rcard(16, 44, 208, 52, C_TILE);
    bn_t[bn_n] = 0;
    if (bn_n)
        text(&F_MED, 26, 58, bn_t, C_TEXT, C_TILE);
    else
        text(&F_MED, 26, 58, nm, C_DIM, C_TILE);
    lcd_rect(26u + bn_n * 11u, 82, 10, 2, C_ACCENT);
    text_c(&F_S8, 110, bn_123 ? "Keys type digits." : "2 to 9: letters   0: space", C_DIM, C_BG);
    text_c(&F_S8, 127, bn_123 ? "*: letters" : "*: digits   1: . , - /", C_DIM, C_BG);
    text_c(&F_S8, 144, "#: delete   OK: save", C_DIM, C_BG);
    text_c(&F_S8, 161, "up to 8 letters", C_DIM, C_BG);
    text_c(&F_S8, 302, "back: cancel", C_DIM, C_BG);
}
static void bn_prow(uint32_t i)
{
    uint32_t b = bn_top + i, sel = i == bt_si, bg = sel ? C_SELR : C_TILE, y = 46u + i * 40u;
    char nm[10];
    bank_name(nm, b + 1u);
    rcard(20, y, 200, 36, bg);
    if (i + 1u < BN_ROWS && bn_top + i + 1u < BANK_N)
        lcd_rect(30, y + 39u, 180, 1, C_SEG);
    text(&F_MED, 32, y + 7u, nm, C_TEXT, bg);
    row_val(112, 198, y + 7u, (bank_sel >> b) & 1u ? "On" : "Off", C_TEXT, bg);
    if (sel)
        text(&F_MED, 202, y + 7u, ">", C_DIM, bg);
}
static void bn_page_draw(void)
{
    char st[BANK_TXT];
    lcd_clear();
    status_top(0);
    text_c(&F_MED, 26, "Scan banks", C_TEXT, C_BG);
    for (uint32_t i = 0; i < BN_ROWS && bn_top + i < BANK_N; i++)
        bn_prow(i);
    bank_note(st);
    text_c(&F_S8, 252, "OK/P1/P2: on/off  *: rename", C_DIM, C_BG);
    text_c(&F_S8, 269, "Up/Down: pick   #: all off", C_DIM, C_BG);
    text_c(&F_S8, 286, "back: Settings", C_DIM, C_BG);
    text_c(&F_S8, 303, st, bank_sel ? C_GREEN : C_DIM, C_BG);
}
/* The bottom line of Settings: the version, or a note while the Caller ID row is selected and on.
   Caller ID uses the radio chip's FSK modem, so DTMF digits are not decoded while it is on. */
static void menu_foot(void)                        /* the line is painted around its text, not under it (no flicker) */
{
    uint32_t warn = menu_i == MI_CID && cid;
    const char *s = warn ? "Caller ID on: DTMF decode off" : "WaveX " FW_VER FW_TAG "  wavexradio.com";
    uint32_t w = slen(s) * F_S8.w, x = (WIDTH - w) >> 1;
    lcd_rect(0, 298, WIDTH, 2, C_BG);
    lcd_rect(0, 300, x, F_S8.h, C_BG);
    lcd_rect(x + w, 300, WIDTH - x - w, F_S8.h, C_BG);
    lcd_rect(0, 300u + F_S8.h, WIDTH, 20u - F_S8.h, C_BG);
    text_c(&F_S8, 300, s, warn ? C_ORNG : C_DIM, C_BG);
}

static void menu_draw(void)
{
    if (menu_i >= MI_N)                            /* 8.5e: a row that is not shown now */
        menu_i = MI_N - 1u;
    if (bt_sub) {
        if (bt_sub == 4u)
            bn_page_draw();
        else if (bt_sub > 1u)
            tn_page_draw();
        else
            bt_page_draw();
        return;
    }
    lcd_clear();
    status_top(0);
    text_c(&F_MED, 26, "Settings", C_TEXT, C_BG);
    rcard(16, MENU_Y, 208, MENU_ROWS * MENU_H, C_TILE);
    for (uint32_t i = 0; i < MI_N; i++)
        menu_row(i);
    menu_foot();                                   /* #25 (chrismyers2000) */
}

static void draw_all(void);
static void home_draw(void)
{
    in_menu = SCR_HOME;
    bt_sub = 0;
    scan_shown = 0;
    v4_rehome();
    if (home4()) {
        draw_home4();
        return;
    }
    lcd_clear();
    lcd_rect(0, 22, WIDTH, 118, C_WALL);
    rcard(6, 30, 228, vfo1 ? Y_CARD_BOT - 30u : Y_OTHER - 34u, C_TILE);
    draw_all();
}

static void menu_move(uint32_t down)
{
    boot_ask = 0;
    uint32_t old = menu_i;
    menu_i = down ? (menu_i + 1 < MI_N ? menu_i + 1 : 0) : (menu_i ? menu_i - 1 : MI_N - 1u);
    if (menu_i < menu_top || menu_i >= menu_top + MENU_ROWS) {     /* the list scrolls */
        menu_top = menu_i < menu_top ? menu_i : menu_i - (MENU_ROWS - 1u);
        for (uint32_t i = menu_top; i < menu_top + MENU_ROWS && i < MI_N; i++)
            menu_row(i);                           /* repaint the rows in place, no screen clear (no flash) */
        menu_foot();
        return;
    }
    menu_row(old);
    menu_row(menu_i);
    menu_foot();
}

static void xf_backup(void);
static void of_put(uint32_t i, uint32_t v);
static uint32_t tt_v, tt_n;
static void menu_change(uint32_t more)
{
    switch (menu_i) {
    case MI_MODE:
        scanning = 0;
        set_mode(more ? (mode == M_FM ? M_CH : mode + 1) : (mode == M_CH ? M_FM : mode - 1));
        before_fm = mode == M_VFO ? M_VFO : M_CH;
        break;
    case MI_DISP: {
        uint32_t was_mode = mode;
        v4_disp_set(more ? (disp_mode < DISP_4VFO ? disp_mode + 1u : DISP_2VFO) : (disp_mode ? disp_mode - 1u : DISP_4VFO));
        if (mode != was_mode) {                    /* 4VFO left FM for VFO: the Mode row changed too */
            for (uint32_t i = 0; i < MI_N; i++)
                menu_row(i);
            menu_foot();
            return;
        }
        break;
    }
    case MI_OFFS:                                 /* its own screen: type it */
        of_open();
        return;
    case MI_SQL:
        if (more && sql < 9u) sql++;
        if (!more && sql > 0u) sql--;
        if (sq_fac && mode != M_FM)
            sq_set(rxf());
        break;
    case MI_STEP:
        step_i = more ? (step_i + 1u < NSTEPS ? step_i + 1 : 0) : (step_i ? step_i - 1 : NSTEPS - 1u);
        break;
    case MI_DEMOD:                                /* Auto (AM in the air band), FM, narrow FM (receive filter), AM */
        rxm = more ? (rxm < 4u ? rxm + 1u : 0) : (rxm ? rxm - 1u : 4u);
        if (mode != M_FM) {
            rf_tune();
            if (is_open)
                rf_audio(1);
        }
        break;
    case MI_MON:
        mon ^= 1u;
        break;
    case MI_FMW:
        fmw_off ^= 1u;
        if (mode == M_FM) {
            if (fmw_off)
                fm_sound_end();                    /* end any voice, sleep the radio chip, music back */
            else
                fm_watch_arm();                    /* wake it and listen on the other side */
        }
        break;
    case MI_SIZE:
        big_text ^= 1u;
        menu_draw();
        return;
    case MI_GPS:
        gps_keep ^= 1u;
        if (gps_keep && !gps_on)
            gps_start();
        if (!gps_keep && gps_on)
            gps_stop();
        break;
    case MI_TZ:
        tz12 = more ? (tz12 < 31u ? tz12 + 1 : 0) : (tz12 ? tz12 - 1 : 31u);
        break;
    case MI_CTCSS:                                 /* their own page: receive, channels */
    case MI_DCS:
        bt_sub = menu_i == MI_CTCSS ? 2u : 3u;
        bt_si = 0;
        tt_v = tt_n = 0;
        tn_page_draw();
        return;
    case MI_BT:                                    /* its own page */
        bt_sub = 1;
        bt_si = 0;
        bt_page_draw();
        return;
    case MI_BL: {                                  /* 5 s, 10 s, 15 s, 30 s, 60 s, Always */
        static const uint8_t ord[6] = { 4, 5, 3, 0, 1, 2 };
        uint32_t i = 0;
        while (i < 5u && ord[i] != bl_i) i++;
        bl_i = ord[more ? (i + 1u < 6u ? i + 1u : 0u) : (i ? i - 1u : 5u)];
        break;
    }
    case MI_CLOSE:                                /* this channel becomes the priority channel, or none */
        prio = (prio || mode != M_CH) ? 0 : ch + 1u;
        break;
    case MI_SAVER:
        saver_lv = more ? (saver_lv < 3u ? saver_lv + 1u : 0) : (saver_lv ? saver_lv - 1u : 3u);
        ps_kick();
        break;
    case MI_SCAN:
        scan_grp = more ? (scan_grp < 4u ? scan_grp + 1u : 0) : (scan_grp ? scan_grp - 1u : 4u);
        break;
    case MI_BANKS:                                 /* its own page */
        bt_sub = 4u;
        bt_si = bn_top = 0;
        bn_ren = 0;
        bn_page_draw();
        return;
    case MI_DELAY:
        scan_delay = more ? (scan_delay < 5u ? scan_delay + 1u : 0) : (scan_delay ? scan_delay - 1u : 5u);
        break;
    case MI_RESUME:
        scan_resume = more ? (scan_resume < 2u ? scan_resume + 1u : 0) : (scan_resume ? scan_resume - 1u : 2u);
        break;
    case MI_SPEED:
        scan_fast ^= 1u;
        if (scanning) {                            /* keep a running Delay, carrier/tone wait and post-hop settle in seconds */
            if (scan_fast) {
                scan_hold *= 2u;
                scan_wait *= 2u;
            } else {
                scan_hold >>= 1u;
                scan_wait = (scan_wait + 1u) >> 1;
            }
        }
        break;
    case MI_SKIPS:                                 /* every channel back into the scan; lockouts clear too */
        for (uint32_t k = SK_WORD; k < SK_WORD + 13u; k++)
            of_put(k, 0xFFFFu);
        tsk_clear();
        if (scanning && mode == M_CH)
            scan_list_build();
        break;
    case MI_SQT:                                   /* the other kind of squelch, from the next look on */
        sq_fac ^= 1u;
        if (mode != M_FM) {
            sq_set(rxf());
            hi = lo = 0;
        }
        break;
    case MI_CID:
        cid ^= 1u;
        t_bg_stop();                               /* the modem is set up afresh for the new kind */
        break;
    case MI_WIDE:                                  /* receive 14-660 and 840-1880 MHz in VFO */
        wide_rx ^= 1u;
        if (!wide_rx && (mode == M_VFO || v4_ctx()) && (freq < 10000000u || freq >= 60000000u)) {
            freq = 14652000u;                      /* back inside the normal range: 146.520 */
            if (v4_ctx()) {
                v4_f[v4_active] = 14652000u;
                v4_quiet = 0;
            }
        }
        break;
    case MI_KNOB:
        knob_banks ^= 1u;
        break;
    case MI_BOOT:                                  /* 8.5e: back to the WaveX start-up screen: Studio's block on the
                                                      memory chip is wiped (picture flag, call sign line, colours,
                                                      sounds, keys); asks for a second press first */
        if (!(stu_fl & 0x7Fu))
            break;
        if (!boot_ask) {
            boot_ask = 1;
            break;
        }
        boot_ask = 0;
        {
            uint32_t woke = xf_wake();
            xw_erase(STU_BASE);
            if (woke)
                hw_release();
        }
        stu_fl = 0;
        if (theme == 5u) {                         /* Studio's colours were in use: the WaveX ones back */
            theme = 0;
            pal_load();
        }
        menu_i = MI_BRI;                           /* the row goes away: the list without it */
        if (menu_top + MENU_ROWS > MI_N) menu_top = MI_N > MENU_ROWS ? MI_N - MENU_ROWS : 0;
        menu_draw();
        return;
    case MI_BRI:                                   /* 8.5e: its own page (knob, Up/Down, P1/P2) */
        bri_open();
        return;
    case MI_SMTR:                                  /* 9.6: its own page, with the live noise reading */
        moff_open();
        return;
    case MI_SOUND:                                 /* 8.5a: WaveX or the DM-32's audio words (FD6818B radios) */
        snd_pref = snd_wx ? 2u : 1u;               /* 8.5b: both chips */
        of_put(SND_WORD, snd_pref);
        if (mode != M_FM)
            rf_tune();
        else if (!fmw_off)
            fm_sound_end();                        /* rearm with the new audio words; end a voice if one played */
        break;
    case MI_CHIP:                                  /* 8.4c: only where the chip reads 4819: its own set-up, or the one
                                                      of 8.4; the chip is started again. Nothing to choose on a 4829. */
        if (chip_id19) {
            chip_set ^= 1u;
            t_bg_stop();
            of_put(CHIP_WORD, chip_set);
            rf_start();
            fm_sleep = 0;                          /* rf_start() leaves the radio chip awake */
            if (mode != M_FM)
                rf_tune();
            else
                fm_sound_end();                    /* sleep or rearm the radio chip; FM music back on */
        }
        break;
    case MI_AUDIO:                                 /* receive audio level: the volume knob gets more room on Low */
        aud_lv = (uint8_t)(more ? (aud_lv < 2u ? aud_lv + 1u : 0) : (aud_lv ? aud_lv - 1u : 2u));
        if (mode != M_FM)
            rf_tune();
        break;
    case MI_BEEP:                                  /* key beep: Off or On */
        beep_m = (uint8_t)((beep_m ^ 1u) & 1u);
        of_put(BEEP_WORD, beep_m + 1u);
        break;
    case MI_DCSI:                                  /* 9.0: DCS polarity: normal, or inverted (D023I and so on) */
        dcs_inv ^= 1u;
        of_put(DCSI_WORD, dcs_inv + 1u);
        if (mode != M_FM)
            rf_tune();
        break;
    case MI_WX:
        wx_on ^= 1u;
        wx_f = 0;                                  /* the channel is chosen afresh */
        wx_last = up_s;
        break;
    case MI_COLOR:
        theme = more ? (theme + 1 < NTHEME ? theme + 1 : 0) : (theme ? theme - 1 : NTHEME - 1u);
        if (theme == 5u && !(stu_fl & 1u)) theme = more ? THEME_AU_LIGHT : 4u;
        pal_load();
        break;
    default:
        home_draw();
        return;
    }
    if (menu_i == MI_MODE || menu_i == MI_COLOR)  /* these alter other rows or the highlight colour */
        for (uint32_t i = 0; i < MI_N; i++)
            menu_row(i);
    else
        menu_row(menu_i);
    menu_foot();
}

/* Swap the side in use (A or B) with the other one. */
static void ab_switch(void)
{
    uint32_t m = other.mode, c = other.ch, f = other.freq;
    if (mode == M_FM)                              /* FM broadcast: back to the radio first, then the side shown below */
        set_mode(before_fm);
    other.mode = mode;
    other.ch = ch;
    other.freq = freq;
    ab ^= 1u;
    ch = c;
    freq = f;
    entry = nentry = 0;
    scanning = 0;
    set_mode(m);
}

#define K_BACK  0u
#define K_OK    1u
#define K_HASH  7u
#define K_STAR  15u
#define K_UP    16u
#define K_DOWN  17u
#define K_P2    18u
#define K_P1    19u
#define K_KNOB_R 20u                               /* the knob on the Apps screen: one app on, as P2 was (not a key; never above 21) */
#define K_KNOB_L 21u
static const uint8_t digit_of[20] = {
    0xFF,0xFF,0xFF,0xFF, 3,6,9,0xFF, 2,5,8,0, 1,4,7,0xFF, 0xFF,0xFF,0xFF,0xFF
};
/* 8.5e: the Brightness page */
static void bri_draw(void)
{
    uint32_t r, p = BRI_PCT, w = p * 2u, t;        /* the bar: 200 dots at 100 % */
    ln_clear(21);
    if (p >= 100u) ln_str(0, "100 %");
    else { t = udiv(p, 10, &r); ln[0] = t ? (char)('0' + t) : ' '; ln[1] = (char)('0' + r); ln_str(3, "%"); }
    lcd_rect(0, 60, WIDTH, 50, C_BG);
    text_c(&F_MED, 70, ln, C_TEXT, C_BG);
    lcd_rect(20, 130, 200, 22, C_TILE);
    lcd_rect(20, 130, w, 22, C_YEL);
}
static void bri_open(void)
{
    in_menu = SCR_BRI;
    tool_bar("BRIGHTNESS");
    bri_draw();
    hint(6, 200, "Knob or Up/Down: change");
    hint(6, 217, "P1 / P2: dimmer / brighter");
    hint(6, 234, "OK or back: done");
}
static void bri_key(uint32_t k)
{
    if (k == K_OK || k == K_BACK) {
        of_put(BRI_WORD, BRI_PCT);
        in_menu = SCR_MENU;
        menu_draw();
        return;
    }
    if ((k == K_UP || k == K_P2) && BRI_PCT < 100u)
        bri = (uint8_t)(BRI_PCT + 5u);
    else if ((k == K_DOWN || k == K_P1) && BRI_PCT > 5u)
        bri = (uint8_t)(BRI_PCT - 5u);
    else
        return;
    bl_on();
    bri_draw();
}

/* 9.6: Settings > S-meter: the meter offset, 0-60 dB, with the live noise reading so it can be set
   against an empty channel. Each dB is two raw counts; the squelch is not changed. */
static uint32_t moff_shown;
static void moff_reading(void)
{
    uint32_t lv = s_level(), v = s_meter_value(rssi), half = v >> 1, show = lv | (half << 8);
    if (show == moff_shown)
        return;
    moff_shown = show;
    lcd_rect(0, 90, WIDTH, 130, C_BG);
    ln[0] = 'S';
    ln[1] = (char)('0' + (lv > 9u ? 9u : lv));
    if (lv > 9u) { ln[2] = '+'; ln_num(3, (lv - 9u) * 10u, 2, '0'); ln[5] = 0; }
    else ln[2] = 0;
    text_c(&F_MED, 96, ln, C_TEXT, C_BG);
    {
        uint32_t r = half < 160u ? 160u - half : 0u;
        ln[0] = '-';
        ln_num(1, r, r > 99u ? 3u : 2u, '0');
        if (r > 99u) { ln_str(4, " dBm"); ln[8] = 0; }
        else { ln_str(3, " dBm"); ln[7] = 0; }
    }
    text_c(&F_MED, 150, ln, C_DIM, C_BG);
    lcd_rect(20, 190, 200, 20, C_TILE);
    lcd_rect(20, 190, lv > 12u ? 200u : lv * 16u, 20, C_GREEN);
}
static void moff_draw(void)
{
    uint32_t d = meter_offset_db;
    lcd_rect(0, 50, WIDTH, 230, C_BG);
    ln_str(0, "Offset ");
    ln_num(7, d, 2, ' ');
    ln_str(10, " dB");
    ln[13] = 0;
    text_c(&F_MED, 60, ln, C_TEXT, C_BG);
    moff_shown = 0xFFFFFFFFu;
    moff_reading();
    hint(6, 230, "Up/Down or knob: 1 dB");
    hint(6, 247, "P1 / P2: less / more");
    hint(6, 264, "OK or back: done");
}
static void moff_open(void)
{
    in_menu = SCR_MOFF;
    tool_bar("S-METER");
    moff_draw();
}
static void moff_key(uint32_t k)
{
    if (k == K_OK || k == K_BACK) {
        of_put(SMTR_WORD, meter_offset_db + 1u);
        in_menu = SCR_MENU;
        menu_draw();
        return;
    }
    if ((k == K_UP || k == K_P2) && meter_offset_db < 60u)
        meter_offset_db++;
    else if ((k == K_DOWN || k == K_P1) && meter_offset_db > 0u)
        meter_offset_db--;
    else
        return;
    moff_draw();
}
static void moff_update(void)
{
    static uint32_t n;
    if (bl_dark)
        return;
    if (++n < 10u)
        return;
    n = 0;
    moff_reading();
}

/* 10.1: Diagnostics page, moved to TOOLS in 10.3. Live numbers for a fault report: firmware and radio
   chip version and set-up, frequency and side, raw 0x67 reading and its calibration, noise, glitch,
   battery ADC, squelch level and threshold, decoded receive and transmit tone or code, the chip's
   status and tone/code registers (0x0C, 0x68, 0x69, 0x6A, 0x51, 0x52, 0x67, 0x65, 0x63, 0x00, 0x10,
   0x78), and (10.4scan) the scan hop rate and main-loop pass time. Read only. */
static void diag_tone(uint32_t at, uint32_t tone, uint32_t dcs)
{
    if (dcs) {
        ln[at] = 'D';
        ln[at + 1u] = (char)('0' + ((dcs >> 6) & 7u));
        ln[at + 2u] = (char)('0' + ((dcs >> 3) & 7u));
        ln[at + 3u] = (char)('0' + (dcs & 7u));
    } else if (tone) {
        char num[6] = { 0 };
        const char *s = tn_str(num, tone, 0);
        if (*s == ' ')
            s++;
        ln[at++] = 'T';
        while (*s)
            ln[at++] = *s++;
    } else
        ln_str(at, "off");
}
static void diag_reg(uint32_t at, uint32_t r, uint32_t v)
{
    static const char hx[] = "0123456789ABCDEF";
    ln[at] = hx[(r >> 4) & 15u];
    ln[at + 1u] = hx[r & 15u];
    ln[at + 2u] = ':';
    ln[at + 3u] = hx[(v >> 12) & 15u];
    ln[at + 4u] = hx[(v >> 8) & 15u];
    ln[at + 5u] = hx[(v >> 4) & 15u];
    ln[at + 6u] = hx[v & 15u];
}
static void diag_put(uint32_t y, uint32_t fg)
{
    text(&F_S8, 4, y, ln, fg, C_BG);
}
static void diag_draw(void)
{
    uint32_t r0 = rf_read_up(0x00), r10 = rf_read_up(0x10), r0c = rf_read_up(0x0C), r68 = rf_read_up(0x68),
             r69 = rf_read_up(0x69), r6a = rf_read_up(0x6A), r51 = rf_read_up(0x51), r52 = rf_read_up(0x52),
             r78 = rf_read_up(0x78), r67 = rf_read_up(0x67), r65 = rf_read_up(0x65), r63 = rf_read_up(0x63);
    uint32_t raw = r67 & 0x1FFu, sig = s_meter_value(raw), lv = s_of(sig), rt = rx_tone(), rd = rx_dcs();

    ln_clear(29);                                  /* firmware and radio chip version / set-up */
    ln_str(0, "FW " FW_VER FW_TAG "  chip ");
    ln_str(15, chip_id19 ? "4819" : "4829");
    if (chip_id19)
        ln_str(20, chip_set ? "8.4" : "Auto");
    diag_put(34, C_TEXT);

    ln_clear(29);                                  /* frequency, channel, mode and side */
    if (mode == M_FM) {
        uint32_t r, mhz = udiv(fm, 10, &r);
        ln_str(0, "FM radio");
        ln_num(9, mhz, 3, ' ');
        ln[12] = '.';
        ln[13] = (char)('0' + r);
        ln_str(14, ab ? " B" : " A");
    } else {
        uint32_t r, mhz = udiv(rxf(), 100000, &r);
        if (mode == M_CH) {
            ln_str(0, "CH ");
            ln_num(3, CH(ch).num, 3, '0');
        } else
            ln_str(0, "VFO");
        if (mhz >= 1000u) {
            ln_num(9, mhz, 4, ' ');
            ln[13] = '.';
            ln_num(14, udiv(r, 100, &r), 3, '0');
        } else {
            ln_num(9, mhz, 3, ' ');
            ln[12] = '.';
            ln_num(13, udiv(r, 10, &r), 4, '0');
        }
        {
            const char *ms = dmr_on ? "DMR" : is_am() ? "AM" : RXM == 2u ? "NFM" : RXM == 4u ? "USB" : "FM";
            uint32_t n = slen(ms);
            ln_str(18, ms);
            ln[19u + n] = ab ? 'B' : 'A';
        }
    }
    diag_put(54, C_TEXT);

    ln_clear(29);                                  /* raw 0x67, corrected reading, S level and dBm */
    ln_str(0, "raw"); ln_num(4, raw, 3, ' ');
    ln_str(8, "sig"); ln_num(12, sig, 3, ' ');
    ln[16] = 'S';
    ln[17] = (char)('0' + (lv > 9u ? 9u : lv));
    if (lv > 9u) {
        ln[18] = '+';
        ln_num(19, (lv - 9u) * 10u, 2, '0');
    }
    {
        uint32_t half = sig >> 1;
        if (half < 160u) {
            uint32_t d = 160u - half;
            if (d >= 100u) {
                ln[22] = '-';
                ln_num(23, d, 3, ' ');
            } else if (d >= 10u) {
                ln[22] = ' ';
                ln[23] = '-';
                ln_num(24, d, 2, '0');
            } else {
                ln[24] = '-';
                ln[25] = (char)('0' + d);
            }
        } else
            ln_num(23, half - 160u, 3, ' ');
    }
    ln_str(26, "dBm");
    diag_put(86, is_open ? C_GREEN : C_TEXT);

    ln_clear(29);                                  /* noise, glitch and battery ADC */
    ln_str(0, "nz"); ln_num(3, r65 & 0x7Fu, 3, ' ');
    ln_str(8, "gl"); ln_num(11, r63 & 0xFFu, 3, ' ');
    ln_str(16, "batt"); ln_num(21, batt, 3, ' ');
    diag_put(106, C_TEXT);

    ln_clear(29);                                  /* squelch level, type, state and threshold */
    ln_str(0, "SQ "); ln[3] = (char)('0' + (sql > 9u ? 9u : sql));
    ln_str(5, sq_fac ? "Factory" : "Classic");
    ln_str(13, mon ? "MON " : is_open ? "OPEN" : "SHUT");
    ln_str(18, "th "); ln_num(21, sq_fac ? sq_op : SQ_TH, 3, ' ');
    diag_put(126, C_TEXT);

    ln_clear(29);                                  /* received and declared tone or code */
    ln_str(0, "RX"); diag_tone(3, rt, rd);
    ln_str(11, "SET"); diag_tone(15, disp_tone(), chan_dcs());
    if (rt || rd)
        ln_str(21, "TSQ");
    diag_put(158, C_TEXT);

    ln_clear(29);
    diag_reg(0, 0x0C, r0c); diag_reg(10, 0x68, r68); diag_reg(20, 0x69, r69);
    diag_put(178, C_TEXT);
    ln_clear(29);
    diag_reg(0, 0x6A, r6a); diag_reg(10, 0x51, r51); diag_reg(20, 0x52, r52);
    diag_put(198, C_TEXT);
    ln_clear(29);
    diag_reg(0, 0x67, r67); diag_reg(10, 0x65, r65); diag_reg(20, 0x63, r63);
    diag_put(230, C_TEXT);
    ln_clear(29);
    diag_reg(0, 0x00, r0); diag_reg(10, 0x10, r10); diag_reg(20, 0x78, r78);
    diag_put(250, C_TEXT);

    ln_clear(29);                                  /* 10.4scan: hops a second and average main-loop pass */
    if (!mlp_ok)
        ln_str(0, "HOP  --.-/s PASS --.--ms");
    else {
        uint32_t rh, rp, d, h = udiv(mlp_hps10, 10u, &rh), ms = udiv(mlp_pcs, 100u, &rp);
        if (ms > 99u) {
            ms = 99u;
            rp = 99u;
        }
        ln_str(0, "HOP");
        ln_num(4, h, 3, ' ');
        ln[7] = '.';
        ln[8] = (char)('0' + rh);
        ln_str(9, "/s PASS ");
        ln_num(17, ms, 2, ' ');
        ln[19] = '.';
        ln[20] = (char)('0' + udiv(rp, 10u, &d));
        ln[21] = (char)('0' + d);
        ln_str(22, "ms");
    }
    diag_put(270, scanning ? C_GREEN : C_TEXT);
}
static void diag_open(void)
{
    in_menu = SCR_DIAG;
    tool_bar("DIAGNOSTICS");
    lcd_rect(4, 78, 232, 1, C_SEG);
    lcd_rect(4, 150, 232, 1, C_SEG);
    lcd_rect(4, 222, 232, 1, C_SEG);
    hint(4, 290, "OK or back: Tools");
    diag_draw();
}
static void diag_key(uint32_t k)
{
    if (k == K_OK || k == K_BACK)
        tl_open();
}
static void diag_update(void)
{
    if (!bl_dark)
        diag_draw();
}

/* Settings > Tone (the VFO's): # jumps between the tones and the DCS codes; digits type one directly:
   a tone in tenths of Hz ("885" = 88.5, "1000" = 100.0), a DCS code by its three digits ("023"). */


/* ---- repeater offset screen (hold # on the home screen, or Settings > Offset) ----------------------
   Types the offset for the channel in use (kept for that channel: every repeater keeps its own) or for
   the VFO. Digits: kHz (600, 5000, 1600 ...). Up: plus, down: minus. OK saves, # goes back to the
   channel list's shift (VFO: no offset), back deletes a digit and leaves when there is nothing typed.
   The screen shows both frequencies before saving. */
static uint32_t of_i, of_val, of_neg, of_typed, of_from;

static void of_write(const uint32_t *idx, const uint32_t *val, uint32_t n)   /* several words, one page write */
{
    volatile uint16_t *pg = (volatile uint16_t *)OF_PAGE;
    volatile uint16_t *buf = (volatile uint16_t *)0x20003000u;  /* spare memory past the program's 4 KB
                                                                    (the update routine's page buffer) */
    uint32_t acr, ok = 1, fresh = pg[511] != OF_MAGIC, blank = !fresh, same = !fresh, k, pm;
    for (k = 0; k < n; k++) {
        if (pg[idx[k]] != val[k])
            same = 0;
        if (fresh || pg[idx[k]] != 0xFFFFu)
            blank = 0;
    }
    if (same)
        return;
    if (!blank) {                                   /* a place is written (or the page is not ours yet):
                                                       keep the others, erase, write back */
        for (uint32_t j = 0; j < 512u; j++)
            buf[j] = fresh ? 0xFFFFu : pg[j];
        for (k = 0; k < n; k++)
            buf[idx[k]] = (uint16_t)val[k];
        buf[511] = OF_MAGIC;
    }
    __asm__ volatile("mrs %0, primask" : "=r"(pm));
    __asm__ volatile("cpsid i");
    acr = FL_ACR;
    FL_ACR = acr & ~0x10u;
    __asm__ volatile("isb");
    if (FL_CR & 0x80u) {
        FL_KEYR = 0x45670123u;
        FL_KEYR = 0xCDEF89ABu;
    }
    FL_SR = 0x35u;
    if (!blank) {
        ok = fl_wait();
        if (ok) {
            FL_CR |= 2u;
            FL_AR = OF_PAGE;
            FL_CR |= 0x40u;
            ok = fl_wait();
            FL_CR &= ~2u;
        }
    }
    for (uint32_t j = 0, k = 0; ok && (blank ? k < n : j < 512u); j++) {
        uint32_t w;
        if (blank) {
            j = idx[k];
            w = val[k];
            k++;
        } else
            w = buf[j];
        if (w == 0xFFFFu)
            continue;
        ok = fl_wait();
        if (!ok)
            break;
        FL_CR |= 1u;
        pg[j] = (uint16_t)w;
        ok = fl_wait();
        FL_CR &= ~1u;
    }
    FL_CR |= 0x80u;
    FL_ACR = acr;
    __asm__ volatile("msr primask, %0" : : "r"(pm));
}
static void of_put(uint32_t i, uint32_t v)          /* v: kHz + 0x8000, or 0xFFFF for none */
{
    uint32_t idx[1] = { i }, val[1] = { v };
    of_write(idx, val, 1u);
}

static int32_t of_now(void)                         /* the value on the screen, in 10 Hz */
{
    int32_t d = (int32_t)(of_val * 100u);
    return of_neg ? -d : d;
}

static void of_fline(uint32_t y, const char *what, uint32_t f, uint32_t color)
{
    uint32_t r, mhz = udiv(f, 100000, &r);
    ln_clear(11);
    ln_str(0, what);
    ln_num(3, mhz, 3, ' ');
    ln[6] = '.';
    ln_num(7, udiv(r, 10, &r), 4, '0');
    lcd_rect(20, y, 200, 18, C_TILE);
    text_c(&F_S8, y, ln, color, C_TILE);
}

static void of_draw_val(void)
{
    char b[10];
    uint32_t f = freq + (uint32_t)of_now();
    of_fmt(b, of_now());
    lcd_rect(20, 96, 200, 30, C_TILE);
    text_c(&F_MED, 98, b, of_typed ? C_TEXT : C_ACCENT, C_TILE);
    of_fline(132, "RX ", freq, C_DIM);
    of_fline(152, "IN ", f, C_CYAN);                 /* where reverse listens: the repeater input */
}

static void of_draw(void)
{
    lcd_clear();
    status_top(0);
    text_c(&F_MED, 26, "Offset", C_TEXT, C_BG);
    if (of_i < OF_VFO) {
        ln_clear(7);
        ln_str(0, "CH ");
        ln_num(3, CH(of_i).num, 3, '0');
        ln_str(7, CH(of_i).name);
    } else {
        ln_clear(3);
        ln_str(0, of_get(of_i, 1) == 1 ? "VFO  auto (band plan)" : of_i == OF_VFO ? "VFO  VHF" : "VFO  UHF");
    }
    text_c(&F_S8, 62, ln, C_DIM, C_BG);
    rcard(16, 86, 208, 92, C_TILE);
    of_draw_val();
    text_c(&F_S8, 196, "0-9: offset in kHz", C_DIM, C_BG);
    text_c(&F_S8, 214, "Up: +    Down: -", C_DIM, C_BG);
    text_c(&F_S8, 232, of_i < OF_VFO ? "OK: save   #: list value" : "OK: save   #: auto", C_DIM, C_BG);
    text_c(&F_S8, 250, "back: delete / leave", C_DIM, C_BG);
}

static void of_open(void)
{
    uint32_t r, m = mode == M_FM ? before_fm : v4_ctx() ? M_VFO : mode;
    int32_t s;
    if (m == M_CH && ch >= OF_VFO)                 /* 8.4: past channel 200 the shift comes from the list */
        return;
    scanning = 0;
    of_from = in_menu;
    of_i = m == M_CH ? ch : OF_VFO + (freq >= 30000000u);   /* the VFO keeps one for VHF and one for UHF */
    s = of_i < OF_VFO ? ch_shift(of_i) : vfo_shift();
    of_neg = s < 0;
    of_val = udiv((uint32_t)(s < 0 ? -s : s), 100, &r);
    of_typed = 0;
    in_menu = SCR_OFFS;
    of_draw();
}

static void of_close(void)
{
    if (of_from == SCR_MENU) {
        in_menu = SCR_MENU;
        menu_draw();
    } else
        home_draw();
}

static void of_key(uint32_t k)
{
    if (k < 20u && digit_of[k] != 0xFFu) {
        if (!of_typed)
            of_val = 0;
        if (of_val < 10000u)
            of_val = of_val * 10u + digit_of[k];
        if (of_val > 30000u)                        /* 30 MHz at most */
            of_val = 30000u;
        of_typed = 1;
        of_draw_val();
    } else if (k == K_UP || k == K_DOWN) {
        of_neg = k == K_DOWN;
        of_draw_val();
    } else if (k == K_BACK) {
        if (of_typed && of_val) {
            of_val = udiv(of_val, 10, &k);
            of_draw_val();
        } else
            of_close();
    } else if (k == K_OK) {
        if (of_typed || of_val <= 30000u) {        /* 9.0: nothing typed over a cross-band shift: the list keeps it */
            rp_f = 0;                              /* an offset typed by hand wins over the repeater list's */
            of_put(of_i, of_val ? (uint32_t)(0x8000 + (of_neg ? -(int32_t)of_val : (int32_t)of_val)) : 0x8000u);
        }
        of_close();
    } else if (k == K_HASH) {
        rp_f = 0;
        of_put(of_i, 0xFFFFu);
        of_close();
    }
}

/* ---- GPS ------------------------------------------------------------------------------------------
   From the factory program (0x08012FF8, 0x0800A040): the receiver is powered by taking PB0 LOW, and
   talks on USART2 (PA2 transmit, PA3 receive, alternate function 1) at 9600 baud, plain NMEA text.
   Its bytes arrive faster than the main loop turns while the screen is being drawn, so they are taken
   by an interrupt: the loader's vector for USART2 jumps through the pointer at 0x20001008. This is
   the only interrupt this firmware uses, and only while the GPS screen is open. */
#define U2_CR1 R32(0x40004400u)
#define U2_BRR R32(0x4000440Cu)
#define U2_ISR R32(0x4000441Cu)
#define U2_ICR R32(0x40004420u)
#define U2_RDR R32(0x40004424u)
#define NVIC_ISER R32(0xE000E100u)
#define NVIC_ICER R32(0xE000E180u)
#define NVIC_ICPR R32(0xE000E280u)
#define GPS_PWR (1u << 0)                          /* PB0, low = on */
static volatile uint8_t gq[256];
static volatile uint32_t gq_w;
static uint32_t gq_r, gps_bytes, gps_lines, gps_bad, gps_new, gps_view, gps_arrow;
static char gl[100];
static uint32_t gl_n;
static char g_time[9], g_lat[14], g_lon[15], g_alt[8], g_date[9];
static uint32_t g_sats, g_kn10, g_course, g_valid;
static int32_t g_lati, g_loni;                    /* position in 1/10000 minute of arc, south and west negative */

void gps_isr(void)
{
    uint32_t st = U2_ISR;
    if (st & 0x0Fu)
        U2_ICR = 0x0Fu;
    if (st & 0x20u) {
        gq[gq_w & 255u] = (uint8_t)U2_RDR;
        gq_w++;
    }
}

void idle_isr(void)
{
}

/* The loader leaves USART1's receive interrupt switched on (its own update protocol uses it). Whenever this
   firmware is not using it, a byte arriving must still be taken away, or the interrupt would fire again
   and again and freeze everything (5.5 froze that way while asking the Bluetooth chip its name). */
void u1_drain_isr(void)
{
    uint32_t st = U_ISR;
    if (st & 0x0Fu)
        U_ICR = 0x0Fu;
    if (st & 0x20u)
        (void)U_RDR;
}

void u1_cable_isr(void)                            /* the cable port: bytes into the ring for poll()/ser_get() */
{
    uint32_t st = U_ISR;
    if (st & 0x0Fu)
        U_ICR = 0x0Fu;
    if (st & 0x20u) {
        uint32_t b = U_RDR & 0xFFu;
        if (cq_w - cq_r < sizeof cq) {
            cq[cq_w & 63u] = (uint8_t)b;
            cq_w++;
        }
    }
}

/* ---- Bluetooth ------------------------------------------------------------------------------------
   From the factory program (0x08012E70, 0x08003914, 0x0800FD06): the module is powered by taking PC5
   HIGH (factory: GPIO_SetBits at 0x08008B66 when the setting is on, ResetBits 0x08008B62 when off;
   5.4-5.6 had this the wrong way round). It is a plain serial bridge to the cable port's USART1, moved
   to PB6 (out) / PB7 (in), alternate function 0, at the same 115200. PA14 reads high while a phone is
   connected; the factory then moves USART1 over and holds PA9 high. Lines of text both ways:
   phone to radio  ?  S  F<hz>  T<message>          radio to phone  #st ...  R<message>  K  X  OK  ERR */
#define BT_PWR (1u << 5)                           /* PC5, high = on */
static volatile uint8_t bq[256];
static volatile uint32_t bq_w;
static uint32_t bq_r, btl_n;
static char btl[64];

static volatile uint32_t bt_bad;                   /* bytes that broke the serial rules: a sign of the wrong speed */
void bt_isr(void)
{
    uint32_t st = U_ISR;
    if (st & 0x0Fu) {
        if (st & 0x06u)
            bt_bad++;
        U_ICR = 0x0Fu;
    }
    if (st & 0x20u) {
        bq[bq_w & 255u] = (uint8_t)U_RDR;
        bq_w++;
    }
    if ((st & 0x80u) && (R32(0x40013800u) & 0x80u)) {   /* room to send */
        if (u1q_r != u1q_w) {
            U_TDR = u1q[u1q_r & 255u];
            u1q_r++;
        } else
            R32(0x40013800u) &= ~0x80u;            /* all sent */
    }
}

static void bt_power(void)
{
    if (bt_on)
        R32(GPIOC + BSRR) = BT_PWR;
    else
        R32(GPIOC + BRR) = BT_PWR;
    make_output(GPIOC, 5);
    R32(GPIOA + MODER) &= ~(3u << 28);             /* PA14: a plain input (it starts as the debug clock) */
    R32(GPIOA + PUPDR) = (R32(GPIOA + PUPDR) & ~(3u << 28)) | (2u << 28);   /* pulled down: reads 0 when off */
}

static void bt_pins(uint32_t on)                   /* USART1 on the Bluetooth module's pins (1) or the cable's (0) */
{
    if (on) {
        R32(GPIOB + 0x20) &= ~0xFF000000u;         /* PB6, PB7: alternate function 0 */
        R32(GPIOB + PUPDR) = (R32(GPIOB + PUPDR) & ~(0xFu << 12)) | (0x5u << 12);
        R32(GPIOB + MODER) = (R32(GPIOB + MODER) & ~(0xFu << 12)) | (0xAu << 12);
        R32(GPIOA + BRR) = 1u << 9;                /* the cable's send pin held LOW, as the factory does */
        make_output(GPIOA, 9);
        make_input_pullup(GPIOA, 10);
    } else {
        R32(GPIOB + BRR) = 1u << 6;                /* the module's receive line held LOW, as the factory does */
        make_output(GPIOB, 6);
        make_input_pullup(GPIOB, 7);
        R32(GPIOA + 0x24) = (R32(GPIOA + 0x24) & ~0xFF0u) | 0x110u;           /* PA9, PA10: function 1 again */
        R32(GPIOA + MODER) = (R32(GPIOA + MODER) & ~(0xFu << 18)) | (0xAu << 18);
    }
}

static void bt_route(uint32_t on)                  /* USART1 to the Bluetooth module (1) or the cable (0) */
{
    uint32_t pm;
    __asm__ volatile("mrs %0, primask" : "=r"(pm));
    __asm__ volatile("cpsid i");
    bt_pins(on);
    u1q_on = 0;
    u1_speed(on ? bt_brr() : cable_brr);
    u1q_on = on;                                   /* linked: what the radio says goes out by interrupt */
    bt_wait = bt_good = bt_bad = 0;
    if (bt_ok < 2u)                                /* a speed once found stays found (until power-off) */
        bt_ok = 0;
    if (on) {
        R32(0x20001004u) = (uint32_t)bt_isr;
        bq_r = bq_w;
        cq_r = cq_w;
        btl_n = 0;
        R32(0x40013800u) |= 0x20u;                 /* receive interrupt */
        NVIC_ICPR = 1u << 27;
        NVIC_ISER = 1u << 27;
    } else {
        NVIC_ICER = 1u << 27;
        R32(0x40013800u) &= ~0x20u;
        cq_clear();
        R32(0x20001004u) = (uint32_t)u1_cable_isr;
        U_ICR = 0x0Fu;
        R32(0x40013800u) |= 0x20u;                 /* the cable port's receive interrupt again */
        NVIC_ICPR = 1u << 27;
        NVIC_ISER = 1u << 27;
    }
    bt_link = on;
    __asm__ volatile("msr primask, %0" : : "r"(pm));
    if (on)
        ps_kick();                                 /* a new Bluetooth link ends a saver nap */
}

/* Naming the module "UV-32". The factory never talks to the module itself, so which command set it
   understands is not known: ask its name the two common ways, try the common rename commands one by one,
   asking again after each, and stop at the first that sticks. Only while no phone is connected. */
static char bt_rx[40];
static uint32_t bt_rxn;

static void at_cmd(const char *s, uint32_t ms)     /* send, then collect the answer for ms milliseconds */
{
    while (*s)
        put((uint8_t)*s++);
    bt_rxn = 0;
    while (ms--)
        while (!(SYST_CSR & 0x10000u)) {
            uint32_t st = U_ISR;
            if (st & 0x0Fu)
                U_ICR = 0x0Fu;
            if (st & 0x20u) {
                uint32_t b = U_RDR & 0xFFu;
                if (bt_rxn < sizeof bt_rx - 1u)
                    bt_rx[bt_rxn++] = (char)(b >= 0x20u && b < 0x7Fu ? b : b == 13u || b == 10u ? '|' : '.');
            }
        }
    bt_rx[bt_rxn] = 0;
}

static uint32_t at_name(char *out)                 /* "...NAME=xyz|" or "NAME:xyz" -> xyz */
{
    uint32_t n = 0;
    for (uint32_t i = 0; i + 5u <= bt_rxn; i++)
        if (bt_rx[i] == 'N' && bt_rx[i + 1u] == 'A' && bt_rx[i + 2u] == 'M' && bt_rx[i + 3u] == 'E'
            && (bt_rx[i + 4u] == '=' || bt_rx[i + 4u] == ':')) {
            for (i += 5u; i < bt_rxn && bt_rx[i] != '|' && n < 15u; i++)
                out[n++] = bt_rx[i];
            break;
        }
    out[n] = 0;
    return n;
}

static uint32_t streq(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

__attribute__((unused)) static void bt_rename(void)
{
    static const char *const ask[2] = { "AT+NAME?\r\n", "AT+NAME\r\n" };
    static const char *const set[3] = { "AT+NAME=UV-32\r\n", "AT+NAMEUV-32\r\n", "AT+NAMEUV-32" };
    char hi[24], was[16], now[16];
    uint32_t q = 2, ok = 0, tried = 0, i;
    if (bt_link || ((R16(GPIOA + IDR) >> 14) & 1u))
        return;                                    /* a phone is connected: our words would go to it */
    __asm__ volatile("cpsid i");
    R32(0x20001004u) = (uint32_t)u1_drain_isr;
    R32(0x40013800u) &= ~0x20u;                    /* the answers are read here, not by an interrupt */
    NVIC_ICER = 1u << 27;
    NVIC_ICPR = 1u << 27;
    if (gps_on)
        __asm__ volatile("cpsie i");
    tool_bar("BLUETOOTH");
    text(&F_S8, 6, 44, "Checking the chip...", C_DIM, C_BG);
    delay_ms(900);                                 /* the module starting up */
    bt_pins(1);
    at_cmd("AT\r\n", 300);
    for (i = 0; i < 23u && bt_rx[i]; i++)
        hi[i] = bt_rx[i];
    hi[i] = 0;
    was[0] = now[0] = 0;
    for (i = 0; i < 2u && q == 2u; i++) {
        at_cmd(ask[i], 300);
        if (at_name(was))
            q = i;
    }
    if (q < 2u && streq(was, "UV-32"))
        ok = 1;
    else if (q < 2u)
        for (i = 0; i < 3u && !ok; i++) {
            at_cmd(set[i], 500);
            tried++;
            at_cmd(ask[q], 300);
            at_name(now);
            ok = streq(now, "UV-32");
        }
    bt_pins(0);
    if (ok && !tried)
        return;                                    /* already ours: nothing to show */
    if (ok) {                                      /* restart it so it shows the new name */
        R32(GPIOC + BRR) = BT_PWR;
        delay_ms(300);
        R32(GPIOC + BSRR) = BT_PWR;
    }
    text(&F_S8, 6, 44, "Chip answer:        ", C_DIM, C_BG);
    text(&F_S8, 6, 64, hi[0] ? hi : "(nothing)", C_TEXT, C_BG);
    text(&F_S8, 6, 96, "Name was:", C_DIM, C_BG);
    text(&F_S8, 92, 96, was[0] ? was : "?", C_TEXT, C_BG);
    text(&F_S8, 6, 116, "Name now:", C_DIM, C_BG);
    text(&F_S8, 92, 116, now[0] ? now : was[0] ? was : "?", C_TEXT, C_BG);
    text(&F_S8, 6, 150, ok ? "Shows as UV-32 now." : q == 2u ? "The chip did not answer." : "Could not rename it.", ok ? C_GREEN : C_RED, C_BG);
    if (!ok)
        text(&F_S8, 6, 170, "Take a photo of this.", C_DIM, C_BG);
    text(&F_S8, 6, 210, "Press a key.", C_DIM, C_BG);
    while (scan() != K_NONE)
        delay_ms(16);
    while (scan() == K_NONE)
        delay_ms(16);
    while (scan() != K_NONE)
        delay_ms(16);
}

/* Bluetooth check: what the module's wires say, live. Its serial out (PB7) is pulled DOWN here, so it reads
   high only if a powered module drives it; the link pin (PA14) is pulled down too. Restarts the module and
   shows anything it says. OK restart, P1 power on/off, P2 send "AT" at the next speed, back: done. */
static void bt_check(void)
{
    static const uint8_t mul[5] = { 1, 12, 3, 2, 6 };
    static const char *const bn[5] = { "115200", "9600", "38400", "57600", "19200" };
    uint32_t bi = 0, heard = 0, last = K_NONE, tick_ = 0, tn = 0, k;
    char tail[24];
    __asm__ volatile("cpsid i");
    if (bt_link)
        bt_route(0);
    R32(0x20001004u) = (uint32_t)u1_drain_isr;
    R32(0x40013800u) &= ~0x20u;
    NVIC_ICER = 1u << 27;
    NVIC_ICPR = 1u << 27;
    if (gps_on)
        __asm__ volatile("cpsie i");
    tool_bar("BT CHECK");
    text(&F_S8, 6, 236, "OK restart  P1 power", C_DIM, C_BG);
    text(&F_S8, 6, 256, "P2 send AT  back: done", C_DIM, C_BG);
    bt_pins(1);
    R32(GPIOB + PUPDR) = (R32(GPIOB + PUPDR) & ~(3u << 14)) | (2u << 14);
    tail[0] = 0;
    k = 2;                                         /* start with a restart */
    while (scan() != K_NONE)                       /* let go of OK first */
        ;
    for (;;) {
        if (k == 2u) {                             /* restart the module and listen from its first breath */
            R32(GPIOC + BRR) = BT_PWR;
            delay_ms(400);
            R32(GPIOC + BSRR) = BT_PWR;
            heard = tn = 0;
            tail[0] = 0;
        }
        k = 0;
        for (uint32_t ms = 0; ms < 20u; ms++)      /* 20 ms of listening */
            while (!(SYST_CSR & 0x10000u)) {
                uint32_t st = U_ISR;
                if (st & 0x0Fu)
                    U_ICR = 0x0Fu;
                if (st & 0x20u) {
                    uint32_t b = U_RDR & 0xFFu;
                    heard++;
                    if (tn == 22u) {
                        for (uint32_t i = 0; i < 21u; i++)
                            tail[i] = tail[i + 1u];
                        tn = 21;
                    }
                    tail[tn++] = (char)(b >= 0x20u && b < 0x7Fu ? b : '.');
                    tail[tn] = 0;
                }
            }
        if (++tick_ >= 10u) {                      /* the screen, five times a second */
            uint32_t pw = (R16(GPIOC + 0x14) >> 5) & 1u, tx = (R16(GPIOB + IDR) >> 7) & 1u, ln_ = (R16(GPIOA + IDR) >> 14) & 1u;
            tick_ = 0;
            text(&F_S8, 6, 44, pw ? "Power:     ON " : "Power:     OFF", pw ? C_GREEN : C_RED, C_BG);
            text(&F_S8, 6, 66, tx ? "Chip out:  HIGH (alive) " : "Chip out:  LOW (silent) ", tx ? C_GREEN : C_RED, C_BG);
            text(&F_S8, 6, 88, ln_ ? "Link pin:  HIGH (paired) " : "Link pin:  LOW (waiting)", ln_ ? C_GREEN : C_DIM, C_BG);
            ln_clear(26);
            ln_str(0, "Heard:");
            ln_num(11, heard > 9999u ? 9999u : heard, 4, ' ');
            ln_str(16, "bytes");
            text(&F_S8, 6, 110, ln, C_TEXT, C_BG);
            lcd_rect(0, 132, WIDTH, 17, C_BG);
            text(&F_S8, 6, 132, tail[0] ? tail : "(nothing yet)", C_TEXT, C_BG);
            ln_clear(26);
            ln_str(0, "Speed:");
            ln_str(11, bn[bi]);
            text(&F_S8, 6, 166, ln, C_DIM, C_BG);
        }
        uint32_t key = scan();
        if (key == last)
            continue;
        last = key;
        if (key == K_BACK)
            break;
        if (key == K_OK)
            k = 2;
        else if (key == K_P1)
            R32(GPIOC + ((R16(GPIOC + 0x14) >> 5) & 1u ? BRR : BSRR)) = BT_PWR;
        else if (key == K_P2) {                    /* next speed, and ask "AT" there */
            bi = bi + 1u < 5u ? bi + 1u : 0;
            R32(0x40013800u) &= ~1u;
            R32(0x4001380Cu) = cable_brr * mul[bi];
            R32(0x40013800u) |= 1u;
            puts_("AT\r\n");
        }
    }
    while (scan() != K_NONE)                       /* let go of back, so Setup stays open */
        ;
    R32(0x40013800u) &= ~1u;                       /* everything back as it was */
    R32(0x4001380Cu) = cable_brr;
    R32(0x40013800u) |= 1u;
    R32(GPIOB + PUPDR) = (R32(GPIOB + PUPDR) & ~(3u << 14)) | (1u << 14);
    bt_pins(0);
    bt_power();
    U_ICR = 0x0Fu;                                /* back to the main loop's cable interrupt */
    cq_clear();
    R32(0x20001004u) = (uint32_t)u1_cable_isr;
    R32(0x40013800u) |= 0x20u;
    NVIC_ICER = 1u << 27;
    NVIC_ICPR = 1u << 27;
    NVIC_ISER = 1u << 27;
    __asm__ volatile("cpsie i");
}

static void bt_line(char c, const char *s, uint32_t n)   /* one line to the phone, when one is connected */
{
    if (!bt_link)
        return;
    put((uint8_t)c);
    for (uint32_t i = 0; i < n && s[i]; i++)
        put((uint8_t)s[i]);
    eol();
}

static void gps_start(void)
{
    uint32_t pm;
    __asm__ volatile("mrs %0, primask" : "=r"(pm));
    __asm__ volatile("cpsid i");
    R32(0x4002101Cu) |= 1u << 17;                 /* USART2 clock */
    R32(GPIOA + 0x20) = (R32(GPIOA + 0x20) & ~0xFF00u) | 0x1100u;       /* PA2, PA3: alternate function 1 */
    R32(GPIOA + PUPDR) = (R32(GPIOA + PUPDR) & ~(3u << 6)) | (1u << 6); /* pull-up on the receive pin */
    R32(GPIOA + MODER) = (R32(GPIOA + MODER) & ~(0xFu << 4)) | (0xAu << 4);
    U2_CR1 = 0;
    U2_BRR = cable_brr * 12u;                     /* the cable port runs at 115200 from the same clock */
    U2_CR1 = 0x0Cu;
    U2_CR1 |= 0x20u;
    U2_CR1 |= 1u;
    R32(0x20001000u) = (uint32_t)idle_isr;        /* the loader's jump table: tick, cable/Bluetooth, GPS */
    R32(0x20001004u) = bt_link ? (uint32_t)bt_isr : (uint32_t)u1_cable_isr;
    R32(0x20001008u) = (uint32_t)gps_isr;
    R32(0x2000100Cu) = (uint32_t)idle_isr;
    NVIC_ICER = 0xFFFFFFFFu;                      /* the GPS port joins the cable/Bluetooth port */
    NVIC_ICPR = 0xFFFFFFFFu;
    NVIC_ISER = (1u << 28) | (1u << 27);
    gq_r = gq_w;
    gl_n = 0;
    gps_bytes = gps_lines = gps_bad = g_fix = g_sats = g_valid = 0;
    g_time[0] = g_lat[0] = g_lon[0] = g_alt[0] = g_date[0] = 0;
    R32(GPIOB + BRR) = GPS_PWR;                   /* power on */
    make_output(GPIOB, 0);
    gps_on = 1;
    __asm__ volatile("msr primask, %0" : : "r"(pm));
}

static void gps_stop(void)
{
    uint32_t pm;
    __asm__ volatile("mrs %0, primask" : "=r"(pm));
    __asm__ volatile("cpsid i");
    NVIC_ICER = 1u << 28;                          /* GPS port off; USART1 stays live */
    NVIC_ICPR = 1u << 28;
    R32(0x20001008u) = (uint32_t)idle_isr;
    U2_CR1 = 0;
    R32(GPIOB + BSRR) = GPS_PWR;
    gps_on = 0;
    __asm__ volatile("msr primask, %0" : : "r"(pm));
}

static uint32_t hexval(char c)
{
    return c >= '0' && c <= '9' ? (uint32_t)(c - '0') : c >= 'A' && c <= 'F' ? (uint32_t)(c - 'A' + 10) : 16u;
}

static void gcopy(char *to, const char *from, uint32_t max)
{
    uint32_t i = 0;
    for (; i + 1 < max && from[i]; i++)
        to[i] = from[i];
    to[i] = 0;
}

static uint32_t gnum10(const char *p)              /* "12.34" -> 123 (tenths) */
{
    uint32_t v = 0;
    while (*p >= '0' && *p <= '9')
        v = v * 10u + (uint32_t)(*p++ - '0');
    v *= 10u;
    if (*p == '.' && p[1] >= '0' && p[1] <= '9')
        v += (uint32_t)(p[1] - '0');
    return v;
}

/* "4758.1234","N" -> "47 58.123 N" (deg = 2 digits) or "122 12.345 W" (deg = 3) */
static void gpos(char *to, const char *v, const char *hemi, uint32_t deg)
{
    uint32_t n = 0, i;
    for (i = 0; v[i]; i++)
        ;
    if (i < deg + 4u) {
        to[0] = 0;
        return;
    }
    for (i = 0; i < deg; i++)
        to[n++] = v[i];
    to[n++] = ' ';
    for (i = deg; v[i] && i < deg + 6u; i++)
        to[n++] = v[i];
    to[n++] = ' ';
    to[n++] = hemi[0] ? hemi[0] : '?';
    to[n] = 0;
}

/* "4758.1234" -> 47 * 600000 + 58.1234 * 10000 */
static int32_t gcoord(const char *v, uint32_t deg)
{
    uint32_t d = 0, m = 0, fr = 0, n = 0, i;
    for (i = 0; i < deg && v[i]; i++)
        d = d * 10u + (uint32_t)(v[i] - '0');
    for (; i < deg + 2u && v[i]; i++)
        m = m * 10u + (uint32_t)(v[i] - '0');
    if (v[i] == '.')
        for (i++; n < 4u && v[i] >= '0' && v[i] <= '9'; i++, n++)
            fr = fr * 10u + (uint32_t)(v[i] - '0');
    for (; n < 4u; n++)
        fr *= 10u;
    return (int32_t)(d * 600000u + m * 10000u + fr);
}

/* One complete line in gl (without the line end): check it, then take what we show. */
static void gps_line(void)
{
    char *f[16];
    uint32_t n = 0, sum = 0, i, star = 0;
    gps_lines++;
    if (gl[0] != '$') {
        gps_bad++;
        return;
    }
    for (i = 1; gl[i] && gl[i] != '*'; i++)
        sum ^= (uint8_t)gl[i];
    star = i;
    if (gl[star] != '*' || hexval(gl[star + 1]) * 16u + hexval(gl[star + 2]) != sum) {
        gps_bad++;
        return;
    }
    gl[star] = 0;
    f[n++] = gl + 1;
    for (i = 1; i < star && n < 16u; i++)
        if (gl[i] == ',') {
            gl[i] = 0;
            f[n++] = gl + i + 1;
        }
    if (f[0][2] == 'G' && f[0][3] == 'G' && f[0][4] == 'A' && n >= 10u) {
        g_fix = (uint32_t)(f[6][0] > '0' && f[6][0] <= '9');
        g_sats = gnum10(f[7]);
        g_sats = (g_sats * 6554u) >> 16;           /* tenths back to a whole number */
        gcopy(g_alt, f[9], sizeof g_alt);
        if (g_fix) {
            g_lati = f[3][0] == 'S' ? -gcoord(f[2], 2) : gcoord(f[2], 2);
            g_loni = f[5][0] == 'W' ? -gcoord(f[4], 3) : gcoord(f[4], 3);
            gpos(g_lat, f[2], f[3], 2);
            gpos(g_lon, f[4], f[5], 3);
        }
        gps_new = 1;
    } else if (f[0][2] == 'R' && f[0][3] == 'M' && f[0][4] == 'C' && n >= 10u) {
        if (f[1][0] && f[1][5]) {                  /* hhmmss -> hh:mm:ss */
            g_time[0] = f[1][0]; g_time[1] = f[1][1]; g_time[2] = ':';
            g_time[3] = f[1][2]; g_time[4] = f[1][3]; g_time[5] = ':';
            g_time[6] = f[1][4]; g_time[7] = f[1][5]; g_time[8] = 0;
        }
        g_valid = f[2][0] == 'A';
        g_kn10 = gnum10(f[7]);
        if (g_valid && g_kn10 >= 10u)              /* one line a second: tenths of a knot, summed */
            trip += g_kn10;
        g_course = (gnum10(f[8]) * 6554u) >> 16;
        if (f[9][0] && f[9][5]) {                  /* ddmmyy -> dd/mm/yy */
            g_date[0] = f[9][0]; g_date[1] = f[9][1]; g_date[2] = '/';
            g_date[3] = f[9][2]; g_date[4] = f[9][3]; g_date[5] = '/';
            g_date[6] = f[9][4]; g_date[7] = f[9][5]; g_date[8] = 0;
        }
        gps_new = 1;
    }
}

/* Called from the main loop: move what the interrupt collected into lines. */
static void gps_poll(void)
{
    while (gq_r != gq_w) {
        char c = (char)gq[gq_r & 255u];
        gq_r++;
        gps_bytes++;
        if (c == '\n' || c == '\r') {
            if (gl_n) {
                gl[gl_n] = 0;
                gps_line();
            }
            gl_n = 0;
        } else if (c == '$') {
            gl[0] = c;
            gl_n = 1;
        } else if (gl_n && gl_n < sizeof gl - 1u)
            gl[gl_n++] = c;
    }
}

/* "hh:mm:ss" in the chosen time zone, or "-" before the receiver knows the time */
/* US zones (tz12 3..7: Alaska to Eastern) move an hour ahead from the 2nd Sunday of March to the
   1st Sunday of November. Worked from the GPS date (UTC), so it can be a few hours off on those two days. */
static uint32_t us_dst(void)
{
    uint32_t d, m, y, r, yy, dow1, first;
    static const uint8_t t[12] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };
    if ((tz12 < 3u || tz12 > 7u) && tz12 != 27u) 
        return 0;
    if (!g_date[0])
        return 0;
    d = (uint32_t)(g_date[0] - '0') * 10u + (uint32_t)(g_date[1] - '0');
    m = (uint32_t)(g_date[3] - '0') * 10u + (uint32_t)(g_date[4] - '0');
    y = 2000u + (uint32_t)(g_date[6] - '0') * 10u + (uint32_t)(g_date[7] - '0');
    if (m > 3u && m < 11u)
        return 1;
    if (m != 3u && m != 11u)
        return 0;
    yy = m < 3u ? y - 1u : y;                      /* day of the week of the 1st (0 = Sunday) */
    udiv(yy + (yy >> 2) - udiv(yy, 100, &r) + udiv(yy, 400, &r) + t[m - 1u] + 1u, 7, &dow1);
    udiv(7u - dow1, 7, &first);
    first += 1u;                                   /* the first Sunday */
    return m == 3u ? d >= first + 7u : d < first;
}

static void local_time(char *out)
{
    uint32_t h, r;
    if (!g_time[0]) {
        out[0] = '-';
        out[1] = 0;
        return;
    }
    h = ((uint32_t)(g_time[0] - '0') * 10u + (uint32_t)(g_time[1] - '0') + 12u + us_dst()) * 60u
        + (uint32_t)(g_time[3] - '0') * 10u + (uint32_t)(g_time[4] - '0') + tz_min();   /* minutes (8.5e: half-hour zones) */
    udiv(h, 1440, &h);
    gcopy(out, g_time, 9);
    {
        uint32_t m, hh = udiv(h, 60, &m);
        out[0] = (char)('0' + udiv(hh, 10, &r));
        out[1] = (char)('0' + r);
        out[3] = (char)('0' + udiv(m, 10, &r));
        out[4] = (char)('0' + r);
    }
}

static const char *const wind8[8] = { "N", "NE", "E", "SE", "S", "SW", "W", "NW" };
static uint32_t moving(void)
{
    return g_valid && g_kn10 >= 15u;              /* a heading only means something while moving */
}

/* 10.4scan: two lines at the bottom of the home screen while the GPS runs. The first is
   "GPS 12mph 235SW   21:39". The second is the current position, e.g. "40.7128N 74.0060W"
   (decimal degrees, four places), when there is a fix. Both use the fixed small font so the two
   lines fit in rows 285-318 in Normal and Large text. */
static uint32_t coord_ln(uint32_t at, int32_t v, char pos, char neg)
{
    uint32_t r, a = (uint32_t)(v < 0 ? -v : v), deg, frac;
    deg = udiv(a, 600000u, &r);
    frac = udiv(r + 30u, 60u, &r);                /* 1/10000 minute to 1/10000 degree, rounded */
    if (frac >= 10000u) {
        frac = 0;
        deg++;
    }
    if (deg >= 100u) {
        ln_num(at, deg, 3, '0');
        at += 3u;
    } else if (deg >= 10u) {
        ln_num(at, deg, 2, '0');
        at += 2u;
    } else
        ln[at++] = (char)('0' + deg);
    ln[at++] = '.';
    ln_num(at, frac, 4, '0');
    at += 4u;
    ln[at++] = v < 0 ? neg : pos;
    return at;
}
static void draw_gps_home(void)
{
    char b[10];
    uint32_t r;
    if (!gps_on || in_menu || bl_dark)
        return;
    ln_clear(28);
    ln_str(0, "GPS");
    if (g_fix) {
        if (g_valid) {                            /* speed and heading come from RMC */
            ln_num(4, udiv(udiv(g_kn10 * 1151u, 1000, &r), 10, &r), 3, ' ');
            ln_str(7, "mph");
            if (moving()) {
                ln_num(11, g_course, 3, '0');
                ln_str(14, wind8[udiv(g_course * 2u + 45u, 90, &r) & 7u]);
            }
        }
    } else
        ln_str(4, gps_bytes ? "no fix" : "no data");
    local_time(b);
    if (b[0] != '-') {
        b[5] = 0;
        ln_str(22, b);
    }
    ln[28] = 0;
    text(&F_S8, 4, Y_GPS, ln, C_DIM, C_BG);
    ln_clear(28);
    if (g_fix) {                                  /* GGA fix quality gives the position */
        uint32_t at = coord_ln(0, g_lati, 'N', 'S');
        ln[at++] = ' ';
        coord_ln(at, g_loni, 'E', 'W');
    }
    ln[28] = 0;
    text(&F_S8, 4, Y_GPS2, ln, C_DIM, C_BG);
}

/* Compass view: a dial with north at the top and an arrow along the direction of travel. A GPS
   only knows which way it is moving, so there is no arrow while standing still. */
static void compass_arrow(uint32_t d, uint32_t color)
{
    static const int8_t sn[16] = { 0, 24, 45, 59, 64, 59, 45, 24, 0, -24, -45, -59, -64, -59, -45, -24 };
    int32_t sx = sn[d & 15u], cx = sn[(d + 4u) & 15u];
    for (int32_t t = 6; t <= 62; t += 2)
        lcd_rect((uint32_t)(118 + ((sx * t) >> 6)), (uint32_t)(168 - ((cx * t) >> 6)), 5, 5, color);
}

static void compass_draw(void)
{
    char b[10];
    uint32_t r, d = udiv(g_course * 16u + 180u, 360, &r) & 15u;
    gps_new = 0;
    if (gps_arrow != 99u)
        compass_arrow(gps_arrow, C_BG);
    text(&F_MED, 115, 74, "N", C_RED, C_BG);
    text(&F_MED, 206, 158, "E", C_TEXT, C_BG);
    text(&F_MED, 115, 242, "S", C_TEXT, C_BG);
    text(&F_MED, 24, 158, "W", C_TEXT, C_BG);
    lcd_rect(116, 166, 9, 9, C_TEXT);
    ln_clear(21);
    if (moving()) {
        gps_arrow = d;
        compass_arrow(d, C_ACCENT);
        ln_str(0, "Heading");
        ln_num(8, g_course, 3, '0');
        ln_str(12, wind8[udiv(g_course * 2u + 45u, 90, &r) & 7u]);
    } else {
        gps_arrow = 99;
        ln_str(0, g_fix ? "Move to get a heading" : "Waiting for a fix");
    }
    text(&F_MED, 6, 36, ln, moving() ? C_ACCENT : C_DIM, C_BG);
    ln_clear(21);
    if (g_fix && g_valid) {
        ln_num(0, udiv(udiv(g_kn10 * 1151u, 1000, &r), 10, &r), 3, ' ');
        ln[3] = '.';
        ln[4] = (char)('0' + r);
        ln_str(6, "mph");
    }
    local_time(b);
    ln_str(12, b);
    text(&F_MED, 6, 286, ln, C_TEXT, C_BG);
}

static void gps_row(uint32_t row, const char *label, const char *value, uint32_t color)
{
    ln_clear(21);
    ln_str(0, label);
    ln_str(8, value);
    text(&F_MED, 6, 40u + row * 28u, ln, color, C_BG);
}

/* 8.5e: My position editor (GPS app, P2). Latitude as 6 digits (40.7128), longitude as 7 (074.0060);
   * flips N/S or E/W, OK goes on to the longitude and then saves, # takes the GPS fix, P1 clears it. */
static uint8_t pe_on, pe_fld, pe_n[2], pe_neg[2];
static char pe_d[2][8];
static void pe_load(uint32_t i, int32_t v)          /* a position into the digits: 1/10000 minute to degrees.dddd */
{
    uint32_t u = (uint32_t)(v < 0 ? -v : v), r, deg, fr, w = i ? 7u : 6u;
    deg = udiv(u, 600000, &r);
    fr = udiv(r, 60, &r);
    pe_neg[i] = v < 0;
    for (uint32_t k = 0; k < w; k++) {             /* from the last digit back: 4 decimals, then the degrees */
        uint32_t *src = k < 4u ? &fr : &deg;
        *src = udiv(*src, 10, &r);
        pe_d[i][w - 1u - k] = (char)('0' + r);
    }
    pe_n[i] = (uint8_t)w;
}
static void pe_draw(void)
{
    lcd_rect(0, 30, WIDTH, 290, C_BG);
    text(&F_MED, 6, 40, "My position", C_TEXT, C_BG);
    for (uint32_t i = 0; i < 2u; i++) {
        uint32_t w = i ? 7u : 6u, p = 0;
        ln_clear(21);
        ln_str(0, i ? "Lon " : "Lat ");
        for (uint32_t k = 0; k < w; k++) {
            if (k == w - 4u) ln[4 + p++] = '.';
            ln[4 + p++] = k < pe_n[i] ? pe_d[i][k] : '_';
        }
        ln[4 + p + 1] = i ? (pe_neg[i] ? 'W' : 'E') : (pe_neg[i] ? 'S' : 'N');
        text(&F_MED, 6, 80u + i * 34u, ln, pe_fld == i ? C_ACCENT : C_TEXT, C_BG);
    }
    text(&F_SML, 6, 160, pos_man ? "Saved: used when there is no fix" : "Not set", pos_man ? C_GREEN : C_DIM, C_BG);
    hint(6, 200, "Digits type, * N/S or E/W");
    hint(6, 217, "OK: next / save   #: GPS fix");
    hint(6, 234, "P1: clear   back: cancel");
}
static void pe_open(void)
{
    pe_on = 1;
    pe_fld = 0;
    if (pos_man) { pe_load(0, pos_lat); pe_load(1, pos_lon); }
    else if (g_fix) { pe_load(0, g_lati); pe_load(1, g_loni); }
    else { pe_n[0] = pe_n[1] = 0; pe_neg[0] = 0; pe_neg[1] = 0; }
    pe_draw();
}
static int32_t pe_val(uint32_t i)                   /* the digits to 1/10000 minute; -1 if out of range */
{
    uint32_t w = i ? 7u : 6u, deg = 0, fr = 0;
    for (uint32_t k = 0; k < w; k++) {
        uint32_t d = (uint32_t)(pe_d[i][k] - '0');
        if (k < w - 4u) deg = deg * 10u + d; else fr = fr * 10u + d;
    }
    if (deg > (i ? 180u : 90u) || (deg == (i ? 180u : 90u) && fr))
        return -1;
    deg = deg * 600000u + fr * 60u;
    return pe_neg[i] ? -(int32_t)deg : (int32_t)deg;
}
static void gps_show(uint32_t view);
static void pe_key(uint32_t k)
{
    uint32_t d = k < 20u ? digit_of[k] : 0xFFu, w = pe_fld ? 7u : 6u;
    if (k == K_BACK) { pe_on = 0; gps_show(0); return; }
    if (d != 0xFFu) {
        if (pe_n[pe_fld] >= w) pe_n[pe_fld] = 0;   /* a full field: typing starts it again */
        pe_d[pe_fld][pe_n[pe_fld]++] = (char)('0' + d);
    } else if (k == K_STAR)
        pe_neg[pe_fld] ^= 1u;
    else if (k == K_HASH && g_fix) {
        pe_load(0, g_lati);
        pe_load(1, g_loni);
    } else if (k == K_P1) {
        pos_man = 0;
        for (uint32_t i = 0; i < 4u; i++) of_put(POS_WORD + i, 0xFFFFu);
        pe_n[0] = pe_n[1] = 0;
    } else if (k == K_UP || k == K_DOWN)
        pe_fld ^= 1u;
    else if (k == K_OK) {
        if (pe_fld == 0 && pe_n[0] == 6u) pe_fld = 1;
        else if (pe_n[0] == 6u && pe_n[1] == 7u && pe_val(0) != -1 && pe_val(1) != -1) {
            uint32_t la, lo;
            pos_lat = pe_val(0); pos_lon = pe_val(1); pos_man = 1;
            la = (uint32_t)(pos_lat + 54000000); lo = (uint32_t)(pos_lon + 108000000);
            of_put(POS_WORD, la >> 16); of_put(POS_WORD + 1u, la & 0xFFFFu);
            of_put(POS_WORD + 2u, lo >> 16); of_put(POS_WORD + 3u, lo & 0xFFFFu);
            pe_on = 0;
            gps_show(0);
            return;
        }
    }
    pe_draw();
}

static void gps_draw(void)
{
    char b[14];
    uint32_t r, q, mph10;
    if (pe_on)                                     /* the editor draws itself, on keys only */
        return;
    if (gps_view) {
        compass_draw();
        return;
    }
    gps_new = 0;
    ln_clear(21);
    if (!gps_bytes)
        gps_row(0, "Status", "no data yet", C_RED);
    else if (!g_fix)
        gps_row(0, "Status", "searching", C_FREQ);
    else {                                         /* with the Maidenhead grid locator */
        uint32_t r, lo = (uint32_t)(g_loni + 108000000), la = (uint32_t)(g_lati + 54000000);
        b[0] = 'f'; b[1] = 'i'; b[2] = 'x'; b[3] = ' ';
        b[4] = (char)('A' + udiv(lo, 12000000, &lo));
        b[5] = (char)('A' + udiv(la, 6000000, &la));
        b[6] = (char)('0' + udiv(lo, 1200000, &lo));
        b[7] = (char)('0' + udiv(la, 600000, &la));
        b[8] = (char)('a' + udiv(lo, 50000, &r));
        b[9] = (char)('a' + udiv(la, 25000, &r));
        b[10] = 0;
        gps_row(0, "Status", b, C_GREEN);
    }
    b[0] = (char)('0' + udiv(g_sats, 10, &r)); b[1] = (char)('0' + r); b[2] = 0;
    gps_row(1, "Sats", b, C_TEXT);
    gps_row(2, "Lat", g_lat[0] ? g_lat : "-", C_TEXT);
    gps_row(3, "Lon", g_lon[0] ? g_lon : "-", C_TEXT);
    gps_row(4, "Alt m", g_alt[0] && g_fix ? g_alt : "-", C_TEXT);
    mph10 = udiv(g_kn10 * 1151u, 1000, &r);        /* knots to miles per hour */
    q = udiv(mph10, 10, &r);
    ln_clear(8);
    ln_num(0, q, 3, ' ');
    ln[3] = '.';
    ln[4] = (char)('0' + r);
    gcopy(b, ln, 8);
    gps_row(5, "Mph", g_valid ? b : "-", C_TEXT);
    if (moving()) {
        ln_clear(10);
        ln_num(0, g_course, 3, '0');
        ln_str(4, wind8[udiv(g_course * 2u + 45u, 90, &r) & 7u]);
        gcopy(b, ln, 10);
        gps_row(6, "Heading", b, C_ACCENT);
    } else
        gps_row(6, "Heading", "- (still)", C_DIM);
    local_time(b);
    gps_row(7, "Time", b, C_TEXT);
    ln_clear(28);
    ln_str(0, "Trip");
    q = udiv(trip, 313, &r);                       /* to hundredths of a mile */
    ln_num(5, udiv(q, 100, &r), 4, ' ');
    ln[9] = '.';
    ln_num(10, r, 2, '0');
    ln_str(13, "mi  P1: 0");
    ln[22] = 0;
    text(&F_SML, 6, 272, ln, C_DIM, C_BG);
    hint(6, 300, "OK: compass   P2: my position");
}

static void gps_show(uint32_t view)
{
    gps_view = view;
    gps_arrow = 99;
    tool_bar(view ? "COMPASS" : "GPS");
    gps_draw();
}

static void gps_open(void)
{
    in_menu = SCR_GPS;
    if (!gps_on)
        gps_start();
    gps_show(0);
}

/* ---- range scanner: sweep a band over and over and keep a list of where signals were found ------- */
static const struct { char name[8]; uint32_t lo, hi; uint16_t step; } bands[] = {
    {"2 m", 14400000, 14800000, 1250}, {"70 cm", 44000000, 45000000, 2500}, {"GMRS", 46255000, 46272500, 1250},
    {"MURS", 15182000, 15460000, 1250}, {"Marine", 15600000, 15740000, 2500}, {"Air", 11800000, 13700000, 2500},
    {"1.25 m", 22200000, 22500000, 2000}, {"MilAir", 22500000, 40000000, 2500}, {"VFO+-1", 0, 0, 0}
};
#define NBANDS (sizeof bands / sizeof bands[0])
#define NHITS 8u
static struct { uint32_t f; uint16_t level, seen; } hits[NHITS];
static uint32_t rg_f, rg_lo, rg_hi, rg_step, rg_bins;
static uint8_t rg_band, rg_wait, rg_dirty;

static void rg_list(void)
{
    rg_dirty = 0;
    for (uint32_t i = 0; i < NHITS; i++) {
        ln_clear(21);
        ln[0] = (char)('1' + i);
        if (hits[i].f) {
            uint32_t r, lv = s_of(s_meter_value(hits[i].level)), mhz = udiv(hits[i].f, 100000, &r);
            ln_num(2, mhz, 3, ' ');
            ln[5] = '.';
            ln_num(6, udiv(r, 10, &r), 4, '0');
            ln[11] = 'S';
            ln[12] = (char)('0' + (lv > 9u ? 9u : lv));
            if (lv > 9u)
                ln[13] = '+';
            ln[15] = 'x';
            ln_num(16, hits[i].seen, 3, ' ');
        }
        text(&F_MED, 6, 88u + i * 24u, ln, hits[i].f ? C_TEXT : C_DIM, C_BG);
    }
}

static void rg_setup(void)
{
    if (bands[rg_band].lo) {
        rg_lo = bands[rg_band].lo;
        rg_hi = bands[rg_band].hi;
        rg_step = bands[rg_band].step;
    } else {                                       /* one megahertz either side of where the radio was */
        rg_lo = sp_home > 11000000u ? sp_home - 100000u : 10000000u;
        rg_hi = sp_home < 58900000u ? sp_home + 100000u : 59900000u;
        rg_step = steps[step_i];
    }
    for (uint32_t i = 0; i < NHITS; i++)
        hits[i].f = 0;
    tool_bar("RANGE SCAN");
    ln_clear(21);
    ln_str(0, "Band");
    ln_str(5, bands[rg_band].name);
    text(&F_MED, 6, 34, ln, C_CYAN, C_BG);
    hint(6, 284, "P1 P2: band   OK: clear list");
    hint(6, 301, "1-8: listen there  back: exit");
    rg_f = rg_lo;
    rg_wait = rg_bins = 0;
    rg_list();
    rf_hop(rg_f);
}

static void rg_open(void)
{
    t_bg_stop();                                   /* the sweep takes the radio chip: normal set-up back first */
    if (mode == M_FM)
        set_mode(before_fm);
    scanning = 0;
    if (is_open)
        squelch(0);
    in_menu = SCR_RANGE;
    sp_home = freq;
    rg_setup();
}

/* Called every 2 ms: one frequency every 8 ms. */
static void rg_tick(void)
{
    uint32_t r, i, low = 0;
    if (++rg_wait < 4u)
        return;
    rg_wait = 0;
    r = rf_read(0x67) & 0x1FFu;
    if (r >= sq_look(rg_f)) {                      /* as strong as the squelch setting asks for */
        for (i = 0; i < NHITS && hits[i].f != rg_f; i++)
            ;
        if (i < NHITS) {
            if (r > hits[i].level) hits[i].level = (uint16_t)r;
            if (hits[i].seen < 999u) hits[i].seen++;
        } else {
            for (i = 0; i < NHITS; i++) {          /* a free place, or else the weakest one if this is stronger */
                if (!hits[i].f) { low = i; break; }
                if (hits[i].level < hits[low].level) low = i;
            }
            if (!hits[low].f || r > hits[low].level) {
                hits[low].f = rg_f;
                hits[low].level = (uint16_t)r;
                hits[low].seen = 1;
            }
        }
        rg_dirty = 1;
    }
    rg_f += rg_step;
    if (rg_f > rg_hi)
        rg_f = rg_lo;
    if ((++rg_bins & 31u) == 0) {
        freq_line(rg_f, 58, C_DIM);
        if (rg_dirty)
            rg_list();
    }
    rf_hop(rg_f);
}

static void rg_key(uint32_t k)
{
    if (k == K_BACK)
        tool_close();
    else if (k == K_P1 || k == K_P2) {
        rg_band = k == K_P2 ? (rg_band + 1 < NBANDS ? rg_band + 1 : 0) : (rg_band ? rg_band - 1 : NBANDS - 1);
        rg_setup();
    } else if (k == K_OK)
        rg_setup();
    else if (k < 20u && digit_of[k] >= 1u && digit_of[k] <= NHITS && hits[digit_of[k] - 1u].f) {
        sp_home = hits[digit_of[k] - 1u].f;        /* listen there, in VFO */
        in_menu = SCR_HOME;
        freq = sp_home;
        set_mode(M_VFO);
        home_draw();
    }
}

static uint32_t isqrt(uint32_t n)
{
    uint32_t r = 0, b = 1u << 30;
    while (b > n)
        b >>= 2;
    for (; b; b >>= 2) {
        if (n >= r + b) {
            n -= r + b;
            r = (r >> 1) + b;
        } else
            r >>= 1;
    }
    return r;
}

/* Distance (hundredths of a mile) and compass bearing (degrees) from here to waypoint i; 0 if too
   far apart for this arithmetic (beyond about 200 miles). Positions are in 1/10000 minute of arc. */
static uint32_t geo(int32_t lat0, int32_t lon0, int32_t lat1, int32_t lon1, uint32_t *brg)
{
    static const uint16_t cosq[10] = { 1024, 1008, 962, 887, 784, 658, 512, 350, 178, 0 };
    int32_t dy = lat1 - lat0, dx = lon1 - lon0;
    uint32_t ax, ay, s = 0, r, a, lat = (uint32_t)(lat0 < 0 ? -lat0 : lat0), d10, c, d;
    if (dx > 2000000 || dx < -2000000 || dy > 2000000 || dy < -2000000)
        return 0;
    d10 = udiv(lat, 6000000, &r);                  /* tens of degrees, and how far into the next ten */
    if (d10 > 8u) d10 = 8u;
    c = cosq[d10] - udiv((cosq[d10] - cosq[d10 + 1]) * (r >> 10), 5859, &a);
    ax = (uint32_t)(dx < 0 ? -dx : dx);
    ax = ((ax >> 4) * c) >> 6;                     /* east-west shrinks with latitude */
    ay = (uint32_t)(dy < 0 ? -dy : dy);
    while (ax > 30000u || ay > 30000u) {
        ax >>= 1;
        ay >>= 1;
        s++;
    }
    d = isqrt(ax * ax + ay * ay) << s;             /* in units of 0.1852 m */
    if (ay >= ax) {
        r = ay ? udiv(ax << 10, ay, &a) : 0;
        a = (r * (46080u + ((16036u * (1024u - r)) >> 10))) >> 20;
    } else {
        r = udiv(ay << 10, ax, &a);
        a = 90u - ((r * (46080u + ((16036u * (1024u - r)) >> 10))) >> 20);
    }
    *brg = dx >= 0 ? (dy >= 0 ? a : 180u - a) : (dy < 0 ? 180u + a : (a ? 360u - a : 0));
    d = udiv(d * 1151u, 100000, &r);
    return d ? d : 1;
}
static void tool_close(void);
static void home_draw(void);
static void gps_stop(void);

/* ---- repeaters near here (7.2) --------------------------------------------------------------------------
   The app REPEAT lists the five repeaters of the list closest to the GPS position (the last one known when
   there is no fix at the moment), with shift, tone, distance and direction. OK goes there in VFO with that
   shift and tone set and the call sign as the name. Typing or dialling a listed repeater's frequency in VFO
   does the same by itself (the nearest repeater on that frequency). P1/P2: all, 2 m only, 70 cm only. */
#define RP_ROWS 5u
static struct { uint32_t d; uint16_t i, brg; } rp_top[RP_ROWS];
static uint32_t rp_pos(void)                       /* 1: a position is known (rp_lat, rp_lon) */
{
    if (g_fix) {
        rp_lat = g_lati;
        rp_lon = g_loni;
        rp_has = 1;
    } else if (pos_man) {                          /* 8.5e: no fix: my position, if one is set */
        rp_lat = pos_lat;
        rp_lon = pos_lon;
        rp_has = 1;
    }
    return rp_has;
}
static void rp_take(uint32_t i)
{
    const Rptr *r = RP_R(i);
    uint32_t k;
    rp_f = r->f;
    rp_shift = r->shift;
    rp_tone = r->tone <= 50u ? r->tone : 0;
    for (k = 0; k < 6u && r->name[k]; k++)
        rp_name[k] = r->name[k];
    rp_name[k] = 0;
}
static void rp_match(void)                         /* the list is sorted by frequency: halve down to it */
{
    uint32_t lo = 0, hi = RP_N, best = 0xFFFFFFFFu, bi = hi, pos = rp_pos(), b, woke;
    rp_f = 0;
    if (!hi)
        return;
    woke = xf_wake();
    while (lo < hi) {
        uint32_t m = (lo + hi) >> 1;
        if (RP_R(m)->f + 60u < freq)                /* within 600 Hz counts: six typed digits cannot say 145.2375 */
            lo = m + 1u;
        else
            hi = m;
    }
    for (; lo < RP_N; lo++) {
        const Rptr *r = RP_R(lo);
        uint32_t d;
        if (r->f > freq + 60u)
            break;
        d = pos ? geo(rp_lat, rp_lon, r->lat, r->lon, &b) : 0;
        if (!d)
            d = 0xFFFFFFF0u;                       /* no position, or out of reach: the first one listed */
        if (d < best) {
            best = d;
            bi = lo;
        }
    }
    if (bi < RP_N) {
        rp_take(bi);
        freq = rp_f;
    }
    if (woke)
        hw_release();
}
static void rp_find(void)                          /* the nearest ones into rp_top, closest first */
{
    static int32_t at[2];
    static uint8_t at_b;                           /* the band it was worked out for, plus one */
    uint32_t n = RP_N, woke;
    int32_t dx, dy;
    if (!rp_pos()) {
        rp_cnt = 0;
        return;
    }
    dx = rp_lat - at[0];
    dy = rp_lon - at[1];
    if (at_b == rp_band + 1u && dx > -3000 && dx < 3000 && dy > -3000 && dy < 3000)
        return;                                    /* same band, within half a kilometre of last time: the list stands */
    at[0] = rp_lat;
    at[1] = rp_lon;
    at_b = (uint8_t)(rp_band + 1u);
    rp_cnt = 0;
    woke = xf_wake();
    for (uint32_t i = 0; i < n; i++) {
        const Rptr *r = RP_R(i);
        uint32_t b, d, j;
        if ((rp_band == 1u && r->f >= 30000000u) || (rp_band == 2u && r->f < 30000000u))
            continue;
        d = geo(rp_lat, rp_lon, r->lat, r->lon, &b);
        if (!d)                                    /* beyond what the arithmetic reaches, about 200 miles */
            continue;
        j = rp_cnt;
        if (j == RP_ROWS) {
            if (d >= rp_top[RP_ROWS - 1u].d)
                continue;
            j = RP_ROWS - 1u;
        }
        for (; j > 0 && rp_top[j - 1u].d > d; j--)
            rp_top[j] = rp_top[j - 1u];
        rp_top[j].d = d;
        rp_top[j].i = (uint16_t)i;
        rp_top[j].brg = (uint16_t)b;
        if (rp_cnt < RP_ROWS)
            rp_cnt++;
    }
    if (woke)
        hw_release();
}
static void rp_draw(void)
{
    static const char *const bn[3] = { "all", "2 m", "70 cm" };
    uint32_t r, q;
    gps_new = 0;
    rp_find();
    rp_fixed = g_fix;
    if (rp_i >= rp_cnt)
        rp_i = 0;
    ln_clear(21);
    ln_str(0, !RP_N ? "No list loaded" : g_fix ? "GPS fix" : pos_man ? "My position" : rp_has ? "Last position" : "Waiting for GPS");
    ln_str(20u - slen(bn[rp_band]), bn[rp_band]);
    lcd_rect(0, 30, WIDTH, 26, C_BG);
    text(&F_MED, 10, 32, ln, !RP_N ? C_RED : g_fix ? C_GREEN : C_FREQ, C_BG);
    for (uint32_t row = 0; row < RP_ROWS; row++) {
        uint32_t y = 58u + row * 42u, sel = row == rp_i && row < rp_cnt, bg = sel ? C_SELR : C_BG;
        lcd_rect(0, y, WIDTH, 41, bg);
        if (row >= rp_cnt)
            continue;
        const Rptr *e = RP_R(rp_top[row].i);
        ln_clear(21);
        ln_num(0, udiv(e->f, 100000, &r), 3, ' ');
        ln[3] = '.';
        ln_num(4, udiv(r, 10, &q), 4, '0');
        for (q = 0; q < 6u && e->name[q]; q++)
            ln[10u + q] = e->name[q];
        text(&F_MED, 10, y + 1u, ln, C_TEXT, bg);
        ln_clear(28);
        of_short(0, e->shift);
        if (e->tone && e->tone <= 50u) {
            uint32_t hz = udiv(tone_regs[e->tone - 1u][0], 10, &r);
            ln_num(7, hz, 3, ' ');
            ln[10] = '.';
            ln[11] = (char)('0' + r);
        } else
            ln_str(7, "no tone");
        ln_num(15, udiv(rp_top[row].d, 100, &r), 3, ' ');
        ln[18] = '.';
        ln[19] = (char)('0' + udiv(r, 10, &q));
        ln_str(21, "mi");
        ln_str(24, wind8[udiv(rp_top[row].brg * 2u + 45u, 90, &r) & 7u]);
        text(&F_S8, 10, y + 24u, ln, sel ? C_TEXT : C_DIM, bg);
    }
}
static void rp_open(void)
{
    in_menu = SCR_RPT;
    if (!gps_on)
        gps_start();
    rp_i = 0;
    rp_seen = up_s;
    tool_bar("REPEATERS");
    hint(10, 274, "OK: tune it in");
    hint(10, 291, "P2: band   back: exit");
    rp_draw();
}
static void rp_key(uint32_t k)
{
    if (k == K_BACK)
        tool_close();
    else if ((k == K_UP || k == K_DOWN) && rp_cnt) {
        rp_i = k == K_DOWN ? (rp_i + 1u < rp_cnt ? rp_i + 1u : 0) : (rp_i ? rp_i - 1u : rp_cnt - 1u);
        rp_draw();
    } else if (k == K_P1 || k == K_P2) {
        rp_band = k == K_P2 ? (rp_band < 2u ? rp_band + 1u : 0) : (rp_band ? rp_band - 1u : 2u);
        rp_i = 0;
        rp_draw();
    } else if (k == K_OK && rp_i < rp_cnt) {       /* there, in VFO, with its shift and tone */
        uint32_t i = rp_top[rp_i].i;
        if (!gps_keep)
            gps_stop();
        in_menu = SCR_HOME;
        rp_take(i);
        freq = rp_f;
        set_mode(M_VFO);
        home_draw();
    }
}

/* ---- tone output: one sine table and the timer 1 sample writer --------------------------------------
   Used for the start-up jingle, the clock alarm, the weather chime and key beep. The formant speech
   generator of the main firmware is removed. 8000 samples a second go to spk_out(), -127..127. */
static const int8_t tts_sin[256] = {0,3,6,9,12,16,19,22,25,28,31,34,37,40,43,46,49,51,54,57,60,63,65,68,71,73,76,78,81,83,85,88,90,92,94,96,98,100,102,104,106,107,109,111,112,113,115,116,117,118,120,121,122,122,123,124,125,125,126,126,126,127,127,127,127,127,127,127,126,126,126,125,125,124,123,122,122,121,120,118,117,116,115,113,112,111,109,107,106,104,102,100,98,96,94,92,90,88,85,83,81,78,76,73,71,68,65,63,60,57,54,51,49,46,43,40,37,34,31,28,25,22,19,16,12,9,6,3,0,-3,-6,-9,-12,-16,-19,-22,-25,-28,-31,-34,-37,-40,-43,-46,-49,-51,-54,-57,-60,-63,-65,-68,-71,-73,-76,-78,-81,-83,-85,-88,-90,-92,-94,-96,-98,-100,-102,-104,-106,-107,-109,-111,-112,-113,-115,-116,-117,-118,-120,-121,-122,-122,-123,-124,-125,-125,-126,-126,-126,-127,-127,-127,-127,-127,-127,-127,-126,-126,-126,-125,-125,-124,-123,-122,-122,-121,-120,-118,-117,-116,-115,-113,-112,-111,-109,-107,-106,-104,-102,-100,-98,-96,-94,-92,-90,-88,-85,-83,-81,-78,-76,-73,-71,-68,-65,-63,-60,-57,-54,-51,-49,-46,-43,-40,-37,-34,-31,-28,-25,-22,-19,-16,-12,-9,-6,-3};
#define TIM1_BASE 0x40012C00u
static uint32_t tts_dead;
static void spk_setup(uint32_t arr, uint32_t mid, uint32_t prescale)
{
    R32(0x40021018u) |= 1u << 11;                                 /* timer 1 clock */
    R32(0x4002100Cu) |= 1u << 11;                                 /* and a clean reset of it */
    R32(0x4002100Cu) &= ~(1u << 11);
    R32(GPIOA + 0x24) = (R32(GPIOA + 0x24) & ~(0xFu << 12)) | (2u << 12);
    R32(GPIOA + 0x00) = (R32(GPIOA + 0x00) & ~(3u << 22)) | (2u << 22);
    R32(TIM1_BASE + 0x28) = prescale;
    R32(TIM1_BASE + 0x2C) = arr;
    R32(TIM1_BASE + 0x30) = 5;
    R32(TIM1_BASE + 0x1C) = 0x6800;                               /* channel 4: pulse width mode, buffered */
    R32(TIM1_BASE + 0x20) = 1u << 12;
    R32(TIM1_BASE + 0x44) = 1u << 15;
    R32(TIM1_BASE + 0x40) = mid;
    R32(TIM1_BASE + 0x14) = 1;
    R32(TIM1_BASE + 0x10) = 0;
    R32(TIM1_BASE + 0x00) = 0x81;
    R32(GPIOC + BSRR) = SPK;
}

static void spk_begin(uint32_t arr, uint32_t mid)
{
    spk_setup(arr, mid, 0);
    delay_ms(30);
}

static void boot_note(uint32_t hz, uint32_t ms);
static void spk_radio_wake(void)                   /* the speaker path needs the radio chip awake */
{
    if (mode == M_FM) {
        if (fm_sleep) {
            rf_wake_word();
            rf_tune();
            fm_sleep = 0;
        }
    } else if (ps_sleep) {
        rf_wake_word();
        rf_tune();
    }
}
static void spk_end(void)                          /* the speaker back to the radio chip, and the chip to its rest state */
{
    R32(GPIOC + BRR) = SPK;
    R32(TIM1_BASE + 0x00) = 0;
    R32(TIM1_BASE + 0x44) = 0;
    R32(GPIOA + 0x00) = R32(GPIOA + 0x00) & ~(3u << 22);
    if (mode == M_FM)
        fm_sound_end();                            /* end any voice, radio chip to rest, music back on */
    else if (ps_sleep) {
        rf_sleep();                                /* the saver's nap continues after the sound */
    } else {
        rf_tune();
        if (wx_ph)
            wx_restore();                          /* a weather look keeps its channel and tone detector */
    }
}
static void stu_play(const uint16_t *nt, uint32_t n, uint32_t off, uint32_t own)   /* a tune: the built-in notes, or Studio's own */
{
    if (own) {
        n = own;
        nt = xr(STU_BASE + off, n * 4u, 0);        /* up to 16 notes of 4 bytes: buffers 0 and 1 */
    }
    for (uint32_t i = 0; i < n; i++)
        boot_note(nt[i * 2u] < 5000u ? nt[i * 2u] : 0, nt[i * 2u + 1u] < 1500u ? nt[i * 2u + 1u] : 1500u);
}
static void msg_chime(void)                        /* new-message sound: two quick rising notes, twice */
{
    static const uint16_t nt[6][2] = { { 1319, 90 }, { 0, 30 }, { 1760, 140 }, { 0, 120 }, { 1319, 90 }, { 1760, 140 } };
    if (is_open)
        squelch(0);
    spk_radio_wake();
    rf_write(0x30, 0x0000);
    spk_begin(1999u, 1000u);
    tts_dead = 0;
    stu_play(nt[0], 6, 0xB8, stu_nc);
    spk_end();
}
static void beep_out(void)                         /* the key beep */
{
    if (is_open)
        squelch(0);
    spk_radio_wake();
    rf_write(0x30, 0x0000);
    spk_begin(1999u, 1000u);
    tts_dead = 0;
    boot_note(1200u, 50u);                         /* notes of 40 ms and more end on the envelope's fall */
    spk_end();
}
/* ---- the second memory chip (serial flash) --------------------------------------------------------
   As the factory firmware uses it: SPI1 on PA5 (clock), PA6 (data in), PA7 (data out), chip select PA8,
   standard commands (03 read, 9F identity, 05/35/15 status). The factory keeps per-radio calibration
   around 0xA000 and its voice prompts from about 0x130000. This part only READS the chip. */
#define SPI1_BASE 0x40013000u
static uint32_t xf_ok;
static void xf_cs(uint32_t on);
static uint32_t xf_byte(uint32_t b);
__attribute__((unused)) static void xf_init(void)
{
    R32(0x40021018u) |= 1u << 12;                                 /* SPI1 clock */
    R32(GPIOA + BSRR) = (1u << 8) | (1u << 15);                    /* chip select high (idle); PA15 high as the factory sets it */
    R32(GPIOA + 0x00) = (R32(GPIOA + 0x00) & ~((0xFFu << 10) | (3u << 30))) | (0x2Au << 10) | (1u << 16) | (1u << 30);  /* PA5-7 alternate, PA8 and PA15 outputs */
    R32(GPIOA + 0x20) &= ~(0xFFFu << 20);                          /* PA5-7: alternate function 0 */
    R32(GPIOA + 0x08) |= (0xFFu << 10) | (3u << 30);               /* fast edges on PA5-8 and PA15, as the factory sets */
    R32(GPIOA + 0x0C) = (R32(GPIOA + 0x0C) & ~(0x3Fu << 10)) | (0x15u << 10);   /* pull-ups on PA5-7 */
    R32(SPI1_BASE + 0x00) = 0;
    R32(SPI1_BASE + 0x04) = (7u << 8) | (1u << 12);                /* 8-bit frames, receive flag at 8 bits */
    R32(SPI1_BASE + 0x00) = (1u << 9) | (1u << 8) | (5u << 3) | (1u << 2) | 3u;   /* soft select, /64 (the speed proven on this radio), master, mode 3 */
    R32(SPI1_BASE + 0x00) |= 1u << 6;
    xf_ok = 1;
    delay_ms(2);
    xf_cs(1);                                     /* wake it, in case it was left asleep */
    xf_byte(0xAB);
    xf_cs(0);
    delay_ms(1);
}

static uint32_t xf_dead;
static uint32_t xf_byte(uint32_t b)
{
    uint32_t n = 0;
    if (xf_dead)
        return 0xFFu;
    while (!(R32(SPI1_BASE + 0x08) & 2u))
        if (++n > 3000u) {
            xf_dead = 1;
            return 0xFFu;
        }
    *(volatile uint8_t *)(SPI1_BASE + 0x0C) = (uint8_t)b;
    n = 0;
    while (!(R32(SPI1_BASE + 0x08) & 1u))
        if (++n > 3000u) {
            xf_dead = 1;
            return 0xFFu;
        }
    return *(volatile uint8_t *)(SPI1_BASE + 0x0C);
}

static void xf_cs(uint32_t on)
{
    for (volatile uint32_t d = 0; d < 20u; d++)
        ;
    R32(GPIOA + (on ? BRR : BSRR)) = 1u << 8;
    for (volatile uint32_t d = 0; d < 20u; d++)
        ;
}

static void xf_read(uint32_t addr, uint8_t *to, uint32_t n)
{
    xf_cs(1);
    xf_byte(0x03);
    xf_byte(addr >> 16);
    xf_byte(addr >> 8);
    xf_byte(addr);
    while (n--)
        *to++ = (uint8_t)xf_byte(0xA5);
    xf_cs(0);
}

static uint32_t xf_id(void)
{
    uint32_t id;
    xf_cs(1);
    xf_byte(0x9F);
    id = xf_byte(0xA5) << 16;
    id |= xf_byte(0xA5) << 8;
    id |= xf_byte(0xA5);
    xf_cs(0);
    return id;
}

static uint32_t xf_bb_id(void)
{
    uint32_t id = 0, moder = R32(GPIOA + 0x00);
    R32(GPIOA + BSRR) = (1u << 5) | (1u << 7);
    R32(GPIOA + 0x00) = (moder & ~(0x3Fu << 10)) | (0x11u << 10);  /* PA5, PA7 outputs; PA6 input */
    xf_cs(1);
    for (uint32_t i = 0; i < 32; i++) {
        uint32_t out = i < 8 ? (0x9Fu >> (7 - i)) & 1u : 1u;
        R32(GPIOA + BRR) = 1u << 5;                                /* clock low: change the output */
        R32(GPIOA + (out ? BSRR : BRR)) = 1u << 7;
        for (volatile uint32_t d = 0; d < 30u; d++)
            ;
        R32(GPIOA + BSRR) = 1u << 5;                               /* clock high: read */
        for (volatile uint32_t d = 0; d < 30u; d++)
            ;
        if (i >= 8)
            id = (id << 1) | ((R32(GPIOA + 0x10) >> 6) & 1u);
    }
    xf_cs(0);
    R32(GPIOA + 0x00) = moder;
    return id;
}


/* Whole-chip backup over the cable: lines "#xd AAAAAA <base64 of 96 bytes> CCCC" (CRC16/XMODEM of the
   96 bytes), then "#xd end SIZE". About four minutes for 2 MB. Reads only. */
static uint16_t crc16x(const uint8_t *p, uint32_t n)
{
    uint32_t c = 0;
    while (n--) {
        c ^= (uint32_t)*p++ << 8;
        for (uint32_t i = 0; i < 8; i++)
            c = (c & 0x8000u) ? ((c << 1) ^ 0x1021u) : (c << 1);
    }
    return (uint16_t)c;
}

__attribute__((unused)) static void xf_backup(void)
{
    static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    uint8_t b[96];
    uint32_t size = 1u << (xf_id() & 0x1Fu), r;
    if (size < 0x10000u || size > 0x1000000u)
        size = 0x200000u;
    tool_bar("MEMORY BACKUP");
    hint(6, 120, "Sending the memory chip");
    hint(6, 137, "over the cable. Keep the");
    hint(6, 154, "loader page open. ~4 min.");
    for (uint32_t a = 0; a < size; a += 96u) {
        uint32_t n = size - a < 96u ? size - a : 96u;
        xf_read(a, b, n);
        puts_("#xd ");
        put_hex(a, 6);
        put(' ');
        for (uint32_t i = 0; i < n; i += 3) {
            uint32_t v = (uint32_t)b[i] << 16 | (i + 1 < n ? (uint32_t)b[i + 1] << 8 : 0) | (i + 2 < n ? b[i + 2] : 0);
            put(b64[v >> 18]);
            put(b64[(v >> 12) & 63u]);
            put(i + 1 < n ? b64[(v >> 6) & 63u] : '=');
            put(i + 2 < n ? b64[v & 63u] : '=');
        }
        put(' ');
        put_hex(crc16x(b, n), 4);
        eol();
        if ((a & 0x7FFFu) == 0) {                  /* progress bar */
            lcd_rect(10, 200, 220, 16, C_SEG);
            lcd_rect(10, 200, udiv((a >> 10) * 220u, size >> 10, &r), 16, C_GREEN);
        }
    }
    puts_("#xd end ");
    put_hex(size, 6);
    eol();
    lcd_rect(10, 200, 220, 16, C_GREEN);
    hint(6, 230, "Done. Press back.");
}

/* Boot report over the cable: identity, status, and the first bytes at the places the factory used. */
__attribute__((unused)) static void xf_report(void)
{
    static const uint32_t at[6] = { 0x000000, 0x00A000, 0x00A020, 0x130000, 0x130100, 0x200000 };
    uint8_t b[16];
    puts_("#xf id=");
    put_hex(xf_id(), 6);
    puts_(" bb=");
    put_hex(xf_bb_id(), 6);
    puts_(" sr=");
    put_hex(R32(SPI1_BASE + 0x08), 4);
    puts_(" cr1=");
    put_hex(R32(SPI1_BASE + 0x00), 4);
    puts_(" pa=");
    put_hex(R32(GPIOA + 0x10), 4);
    puts_(" moder=");
    put_hex(R32(GPIOA + 0x00), 8);
    eol();
    for (uint32_t i = 0; i < 6; i++) {
        xf_read(at[i], b, 16);
        puts_("#xf ");
        put_hex(at[i], 6);
        put('=');
        for (uint32_t k = 0; k < 16; k++)
            put_hex(b[k], 2);
        eol();
    }
}


/* ---- loading the voice into the memory chip, from the voice page over the cable ----------------------
   The page sends frames  5A A5 cmd addr(3) len(2) data crc(2)  (CRC16/XMODEM over cmd..data); the radio
   answers 06 (done) or 15 + a reason. Commands: H hello (answer 06 + identity + status), E erase the 4 KB
   sector at addr, W write up to 256 bytes inside one page (then read back and compared), Q finished.
   Only the free areas listed below can be erased or written: the radio's own data is never touched. */
static uint32_t vc_allowed(uint32_t a, uint32_t n)   /* 8.5: the lists, Studio and the boot picture; nothing else */
{
    return a >= PIC_BASE && a + n <= 0x200000u;
}

static uint32_t xf_status(void)
{
    uint32_t v;
    xf_cs(1);
    xf_byte(0x05);
    v = xf_byte(0xA5);
    xf_cs(0);
    return v;
}

static uint32_t xf_wait(uint32_t ms)
{
    for (uint32_t t = 0; t < ms * 10u; t++) {
        if (!(xf_status() & 1u))
            return 1;
        for (volatile uint32_t d = 0; d < 800u; d++)
            ;
    }
    return 0;
}

static void xf_wren(void)
{
    xf_cs(1);
    xf_byte(0x06);
    xf_cs(0);
}

static int32_t ser_get(uint32_t ms)
{
    for (uint32_t t = 0; t < ms * 4000u; t++) {
        if (cq_r != cq_w) {
            uint32_t b = cq[cq_r & 63u];
            cq_r++;
            return (int32_t)b;
        }
    }
    return -1;
}

/* ---- 8.5: the link with wavexradio.com, by cable or Bluetooth ----------------------------------------
   Frames: 5A A5, a command letter, a 3-byte address, a 2-byte length, the data, CRC-16/XMODEM of command..data
   (address, length and CRC high byte first). The answer is 06 (then what was asked for) or 15 and a reason.
     H  hello: the memory chip's id (3 bytes) and status byte
     V  version: 8, 5, what this build can do (bit 0 read, bit 1 Studio), the number of channels (2 bytes), 2 spare
     R  read: the data is the count (2 bytes, 1 to 256); address below 200000 = the memory chip, 801000 to 81FFFF =
        the program and its saved pages; answer: the bytes, then their CRC
     E  erase the 4 KB sector at the address      W  write up to 256 bytes within one page, read back and compared
     T  choose the colour theme (data: 0 to 5)    Q  finish: the radio restarts if anything was changed
     B  scan banks chosen (10.4scan): 2 bytes, low first (bit 0 = bank 1; 0 = all channels); kept in BANK_WORD
     N  scan bank names (10.4scan): 120 bytes, 15 names of 8 characters, bank 1 first, zero padded; kept in
        BANK_NAME_WORD (words 260 to 319)
   Only 180000 to 1FFFFF can be erased or written: the lists, Studio and the boot picture. Never the factory's
   calibration, never the heard log, never the program. */
#define SCR_SEC 0x1EE000u
#define JRN_SEC 0x1EF000u
#define XPG ((uint8_t *)0x20003600u)               /* a page of the chip, in the spare memory */
static uint32_t xw_erase(uint32_t a)               /* wipe the 4 KB sector at a */
{
    if (a < PIC_BASE || a >= 0x200000u)            /* never below the free area, whoever asks */
        return 0;
    xf_wren();
    xf_cs(1); xf_byte(0x20); xf_byte(a >> 16); xf_byte(a >> 8); xf_byte(a); xf_cs(0);
    return xf_wait(600);
}
static uint32_t xw_page(uint32_t a, const uint8_t *d, uint32_t n)   /* up to 256 bytes within one page */
{
    if (a < PIC_BASE || a + n > 0x200000u)
        return 0;
    xf_wren();
    xf_cs(1); xf_byte(0x02); xf_byte(a >> 16); xf_byte(a >> 8); xf_byte(a);
    while (n--)
        xf_byte(*d++);
    xf_cs(0);
    return xf_wait(20);
}
static uint8_t lk_bt;
static int32_t lk_get(uint32_t ms)
{
    if (!lk_bt)
        return ser_get(ms);
    for (uint32_t t = 0; t < ms * 32000u; t++)      /* Bluetooth: the interrupt collects the bytes; they come in bursts */
        if (bq_r != bq_w) {
            uint32_t c = bq[bq_r & 255u];
            bq_r++;
            return (int32_t)c;
        }
    return -1;
}
static uint32_t lk_run(uint32_t how)                /* 0: from Tools, by cable; 1: by Bluetooth; 2: the website knocked on the cable */
{
    uint8_t *buf = (uint8_t *)0x20003400u;          /* spare memory (the update routine's page buffer) */
    uint32_t moved = 0, frames = 0, r, idle = 0, dirty = 0;
    lk_bt = how == 1u;
    lk_cable = how != 1u;                          /* stop poll() taking bytes before the wake delay below */
    if (how != 2u)                                 /* tools and Bluetooth start clean; a website knock keeps its bytes */
        cq_r = cq_w;
    bl_wake();                                     /* the link screen is there to be seen */
    ps_kick();                                     /* computer activity ends any saver nap */
    xf_wake();
    tool_bar("WAVEX LINK");
    if (how) {
        hint(6, 60, "Linked with wavexradio.com.");
        hint(6, 77, "Do not switch off.");
    } else {
        hint(6, 60, "Open wavexradio.com/radio");
        hint(6, 77, "and click Connect.");
        hint(6, 94, "Keep the cable plugged in.");
    }
    hint(6, 290, "back: stop");
    if (!lk_bt) {
        R32(GPIOA + 0x24) = (R32(GPIOA + 0x24) & ~(0xFu << 8)) | (1u << 8);    /* PA10: the cable's data in */
        R32(GPIOA + 0x00) = (R32(GPIOA + 0x00) & ~(3u << 20)) | (2u << 20);
        R32(0x40013800u) |= 1u << 2;                                     /* receiver on */
        U_ICR = 0x0Fu;
    }
    for (;;) {
        int32_t c = lk_get(16);
        uint32_t cmd, addr, len, crc, ok = 0, why = 'F';
        if (c < 0) {                               /* quiet: look at the keys now and then (a frame that starts meanwhile is lost) */
            if ((++idle & 15u) == 0 && scan() == K_BACK)
                break;
            if (how == 2u && !frames && idle > 240u)      /* a knock, and then nothing */
                break;
            continue;
        }
        if (c != 0x5A || lk_get(50) != 0xA5)
            continue;
        for (len = 0; len < 6; len++) {
            c = lk_get(50);
            if (c < 0) break;
            buf[len] = (uint8_t)c;
        }
        if (len < 6)
            continue;
        cmd = buf[0];
        addr = (uint32_t)buf[1] << 16 | (uint32_t)buf[2] << 8 | buf[3];
        len = (uint32_t)buf[4] << 8 | buf[5];
        if (len > 256u)
            continue;
        for (r = 0; r < len + 2u; r++) {
            c = lk_get(50);
            if (c < 0) break;
            buf[6 + r] = (uint8_t)c;
        }
        if (r < len + 2u)
            continue;
        crc = (uint32_t)buf[6 + len] << 8 | buf[7 + len];
        if (crc16x(buf, 6 + len) != crc) {
            put(0x15); put('C');
            continue;
        }
        if ((++frames & 31u) == 0) {
            ln_clear(21);
            ln_num(0, moved >> 10, 5, ' ');
            ln_str(6, "KB");
            text(&F_MED, 6, 140, ln, C_GREEN, C_BG);
        }
        if (cmd == 'H') {
            uint32_t id = xf_id();
            put(0x06); put(id >> 16); put(id >> 8); put(id); put(xf_status());
            continue;
        }
        if (cmd == 'V') {
            /* 9.0: the website sends receive tones to 9.0 and later only. caps bit 0 read, bit 1 Studio,
               10.4scan: bit 2 scan banks over the link (B command, BANK_WORD at flash word 259),
               bit 3 scan bank names over the link (N command, BANK_NAME_WORD at flash words 260 to 319),
               bit 4 FM radio channels (FMX block at 0x1C8000 through the plain R/E/W commands). */
            static const uint8_t v[5] = { 0x06, 9, 0, 31, 0 };
            for (r = 0; r < 4u; r++)
                put(v[r]);
            put(NCHAN); put(NCHAN >> 8); put(0); put(0);
            continue;
        }
        if (cmd == 'Q') {
            put(0x06);
            break;
        }
        if (cmd == 'R') {
            uint32_t n = (uint32_t)buf[6] << 8 | buf[7];
            if (len == 2u && n - 1u < 256u && (addr + n <= 0x200000u || (addr >= 0x801000u && addr + n <= 0x820000u))) {
                if (addr < 0x200000u)
                    xf_read(addr, buf + 8, n);
                else
                    for (r = 0; r < n; r++)
                        buf[8 + r] = *(const uint8_t *)(0x08000000u + (addr & 0x1FFFFu) + r);
                crc = crc16x(buf + 8, n);
                put(0x06);
                for (r = 0; r < n; r++)
                    put(buf[8 + r]);
                put(crc >> 8); put(crc);
                moved += n;
                continue;
            }
            why = 'A';
        } else if (cmd == 'B') {                       /* 10.4scan: scan banks chosen, 2 bytes low first */
            if (len == 2u) {
                bank_sel = ((uint32_t)buf[6] | ((uint32_t)buf[7] << 8)) & BANK_MASK;
                bank_save();
                if (scanning && mode == M_CH) {
                    scan_list_build();
                    if (!scan_list_any())
                        scanning = 0;
                }
                ok = 1;
            } else
                why = 'A';
        } else if (cmd == 'N') {                       /* 10.4scan: scan bank names, 15 x 8 characters, bank 1 first */
            if (len == BANK_N * BANK_NLEN) {
                bank_names_set(buf + 6);
                ok = 1;
            } else
                why = 'A';
        } else if (cmd == 'T') {
            if (len == 1u && buf[6] <= 5u) {
                theme = buf[6];
                set_save();
                ok = dirty = 1;
            }
        } else if (cmd == 'E') {
            if ((addr & 0xFFFu) || !vc_allowed(addr, 4096u))
                why = 'A';
            else {
                ok = xw_erase(addr);
                why = 'T';
                dirty = 1;
            }
        } else if (cmd == 'W') {
            if (!len || ((addr & 0xFFu) + len) > 256u || !vc_allowed(addr, len))
                why = 'A';
            else {
                uint8_t back[32];
                ok = xw_page(addr, buf + 6, len);
                why = 'T';
                dirty = 1;
                for (r = 0; ok && r < len; r += 32u) {              /* read back and compare */
                    uint32_t n = len - r > 32u ? 32u : len - r;
                    xf_read(addr + r, back, n);
                    for (uint32_t i = 0; i < n; i++)
                        if (back[i] != buf[6 + r + i]) {
                            ok = 0;
                            why = 'V';
                        }
                }
                if (ok)
                    moved += len;
            }
        }
        if (ok)
            put(0x06);
        else {
            put(0x15);
            put(why);
        }
    }
    lk_cable = 0;
    cq_clear();
    lk_ff = 0;
    hw_release();
    if (dirty) {                                    /* a fresh start reads the new lists, colours and picture */
        delay_ms(40);
        restart();
    }
    return frames;
}

/* ---- Caller ID (MDC1200) and DTMF receive ---------------------------------------------------------
   Receive-only decoder.  The radio chip's data modem decodes MDC1200 (1200 bit/s FSK) for the Caller ID
   setting; the chip's DTMF detector reports digits.  Both run in the background on the home screen.  The
   FSK modem is shared, so DTMF decode is off while Caller ID is on.  Nothing is transmitted. */
static uint8_t t_rx[32];
static uint16_t t_saved[9];
/* The modem's own registers. 0x2B is not here: the modem never writes it (only the removed transmit path did),
   and rf_tune() may change it on the same frequency (tone, code, AM or Sound). */
static const uint8_t t_regs[9] = { 0x58, 0x59, 0x5A, 0x5B, 0x5C, 0x5D, 0x5E, 0x70, 0x72 };
static uint32_t t_rxact, t_rxi, t_armed, t_wait;
static const char t_taps[10][8] = { " 0", ".,?!-/1", "ABC2", "DEF3", "GHI4", "JKL5", "MNO6", "PQRS7", "TUV8", "WXYZ9" };

static void t_common(uint32_t size)
{
    rf_write(0x70, (1u << 7) | 96u);
    rf_write(0x72, 4646);
    rf_write(0x58, 0x0301);
    rf_write(0x5A, 0x3072);
    rf_write(0x5B, 0x576C);
    rf_write(0x5C, 0x5625);
    rf_write(0x5D, size << 8);
}

static void t_rx_restart(void)                     /* modem FIFO and flags start clean; any packet in flight is dropped */
{
    t_rxact = 0;
    t_wait = 0;
    rf_write(0x59, 0xC008);
    rf_write(0x59, 0x0008);
    rf_write(0x02, 0);
    rf_write(0x59, 0x1008);
}

static void t_retuned(void)                        /* frequency or mode changed on home: keep the modem set-up, restart its FIFO */
{
    if (t_armed)
        t_rx_restart();
}

static void t_modem_rx(void)
{
    t_mdc = cid;
    if (t_mdc) {                                   /* MDC1200: 1200 bit/s, the 4 last sync bytes as they are on the air, 14 bytes */
        rf_write(0x70, 0x00E0);
        rf_write(0x72, 12389);
        rf_write(0x58, 0x3F03);
        rf_write(0x5A, 0x7240);
        rf_write(0x5B, 0x99A7);
        rf_write(0x5C, 0x5625);
        rf_write(0x5D, 13u << 8);
    } else
        t_common(34);                              /* FSK modem set up for incoming packets: flag events and DTMF digits */
    rf_write(0x5E, (64u << 3) | 1u);
    rf_write(0x3F, 0x3C02);                        /* packet and DTMF events, and the tail-tone detector */
    t_rxact = 0;
    t_rx_restart();
}

/* MDC1200 received: undo the send side (bit = previous ^ air bit ^ 1, the sync ends in a 1), de-interleave,
   check the CRC. Checked against the encoder in mdc/rx2.py. */
static uint32_t cid_last, dt_rn;
static char dt_rx[17];
static void mdc_take(void)
{
    uint8_t raw[14], d[14];
    uint32_t prev = 1, n, k;
    char m[12];
    for (n = 0; n < 14u; n++) {
        uint32_t a = t_rx[n] ^ (t_neg ? 0xFFu : 0), o = 0;
        for (k = 0; k < 8u; k++) {
            prev ^= ((a >> (7u - k)) & 1u) ^ 1u;
            o = (o << 1) | prev;
        }
        raw[n] = (uint8_t)o;
    }
    for (n = 0; n < 14u; n++)
        d[n] = 0;
    n = 0;
    for (uint32_t i = 0; i < 16u; i++)             /* bit n of the result came from air position m*16 + i */
        for (uint32_t m = 0, q = i; m < 7u; m++, n++, q += 16u)
            if ((raw[q >> 3] >> (7u - (q & 7u))) & 1u)
                d[n >> 3] |= (uint8_t)(1u << (n & 7u));
    k = 0;
    for (n = 0; n < 4u; n++) {
        k ^= d[n];
        for (uint32_t b = 0; b < 8u; b++)
            k = k & 1u ? (k >> 1) ^ 0x8408u : k >> 1;
    }
    if ((k ^ 0xFFFFu) != (uint32_t)(d[4] | d[5] << 8))
        return;
    cid_last = (uint32_t)d[2] << 8 | d[3];
    m[0] = 'M'; m[1] = 'D'; m[2] = 'C'; m[3] = ' ';
    for (n = 0; n < 4u; n++) {
        k = (cid_last >> (12u - 4u * n)) & 15u;
        m[4 + n] = (char)(k < 10u ? '0' + k : 'A' + k - 10u);
    }
    m[8] = 0;
    note(m);
    sq_note = 250;
}

/* DTMF heard: digits within three seconds of each other build one line, shown on home. */
static uint32_t dt_rat;
static void dtmf_got(uint32_t c)
{
    if (rxf() >= 10800000u && rxf() < 11800000u)  /* 8.1c: a VOR's 1020 Hz ident is not DTMF */
        return;
    if (up_s - dt_rat > 3u || dt_rn >= 16u)
        dt_rn = 0;
    dt_rat = up_s;
    dt_rx[dt_rn++] = "0123456789ABCD*#"[c];
    dt_rx[dt_rn] = 0;
    {
        char m[22];
        uint32_t n = 0;
        m[n++] = 'D'; m[n++] = 'T'; m[n++] = 'M'; m[n++] = 'F'; m[n++] = ' ';
        for (uint32_t i = 0; i < dt_rn && n < 21u; i++)
            m[n++] = dt_rx[i];
        m[n] = 0;
        note(m);
        sq_note = 200;
    }
}

static void t_word(void)
{
    uint32_t w = rf_read(0x5F);
    if (t_rxi < 32u) t_rx[t_rxi] = (uint8_t)w;
    if (t_rxi + 1u < 32u) t_rx[t_rxi + 1u] = (uint8_t)(w >> 8);
    t_rxi = t_rxi + 2u > 32u ? 32u : t_rxi + 2u;
}

/* From the sync word to the end of a packet (under a second) this stays with the chip, but a key press
   is never held back: the poll returns at once while a key is down and the wait resumes on a later pass. */
static void t_modem_poll(void)
{
    uint32_t flags;
    for (uint32_t n = 0; n < 1000u; n++) {
        if (!(rf_read(0x0C) & 1u)) {
            if (!t_rxact)
                return;
            if (!t_wait) {
                t_rx_restart();
                return;
            }
            if (scan() != K_NONE)                  /* a key is pending: the main loop handles it first */
                return;
            t_wait--;
            delay_ms(2);
            continue;
        }
        if ((n & 15u) == 0 && scan() != K_NONE)    /* active packet: still give way to a pending key */
            return;
        rf_write(0x02, 0);
        flags = rf_read(0x02);
        if (flags & 2u) {                          /* a data signal starts: keep the warble out of the speaker */
            text_hush = 60;
            if (is_open)
                squelch(0);
            t_neg = (rf_read(0x0B) >> 7) & 1u;
            t_rxact = 1;
            t_rxi = 0;
            t_wait = 60;
        }
        if ((flags & 0x1000u) && t_rxact) {
            t_word();
            t_wait = 60;
        }
        if ((flags & 0x0400u) && is_open && tone_lost && (rx_tone() || rx_dcs())) {   /* the other radio's tail tone: shut now
                                                                                          (9.0c: not while the tone or code itself is still found) */
            text_hush = 20;
            squelch(0);
        }
        if (flags & 0x0800u)                       /* a DTMF digit */
            dtmf_got((rf_read(0x0B) >> 8) & 15u);
        if (flags & 0x2000u) {
            if (t_rxact && t_mdc) {
                while (t_rxi < 14u)
                    t_word();
                t_rxact = 0;
                R32(GPIOC + BSRR) = LAMP;
                mdc_take();
                R32(GPIOC + BRR) = LAMP;
            } else
                t_rxact = 0;
            t_rx_restart();
        }
    }
}

static void t_poll(void)                           /* called every pass on home: decode MDC1200 and DTMF */
{
    t_modem_poll();
}

static void t_close(void)
{
    if (!t_armed)
        return;
    t_armed = 0;
    t_rxact = 0;
    t_wait = 0;
    rf_write(0x3F, 0);
    rf_write(0x59, 0xC000);
    for (uint32_t i = 0; i < sizeof t_regs; i++)
        rf_write(t_regs[i], t_regs[i] == 0x59 ? t_saved[i] & 0x07FFu : t_saved[i]);
    rf_write(0x02, 0);
    rf_tune();
}

static void t_bg_stop(void)
{
    if (t_armed)
        t_close();
}

static void t_bg_arm(void)
{
    if (t_armed)
        return;
    for (uint32_t i = 0; i < sizeof t_regs; i++)
        t_saved[i] = (uint16_t)rf_read(t_regs[i]);
    t_armed = 1;
    t_modem_rx();
}

/* Bluetooth, continued: watch the connected pin, take whole lines from the phone, answer them. */
static void bt_dec(uint32_t v)
{
    char b[11];
    uint32_t n = 0, r;
    do {
        v = udiv(v, 10, &r);
        b[n++] = (char)('0' + r);
    } while (v);
    while (n)
        put((uint8_t)b[--n]);
}

static void bt_deg(int32_t v)                      /* 1/10000 minute of arc to 1/100000 degree */
{
    uint32_t m = v < 0 ? (uint32_t)-v : (uint32_t)v, r;
    if (v < 0)
        put('-');
    bt_dec(udiv(m, 6, &r));
}

static void bt_status(void)                        /* S;hz;name;S units;open;tx;battery %;lat,lon */
{
    uint32_t c;
    put('S');
    put(';');
    bt_dec(mode == M_FM ? fm * 100000u : freq * 10u);
    put(';');
    if (mode == M_FM)
        puts_("FM radio");
    else if (mode == M_CH)
        puts_(CH(ch).name);
    else if ((c = chan_at(freq)) != 0)
        puts_(CH(c - 1u).name);
    else
        puts_("VFO");
    put(';');
    bt_dec(mode == M_FM ? 0 : s_level());
    put(';');
    put(is_open ? '1' : '0');
    put(';');
    put('0');                     /* receiver only: never transmits */
    put(';');
    bt_dec(batt ? batt_pct() : 0);
    put(';');
    if (g_fix) {
        bt_deg(g_lati);
        put(',');
        bt_deg(g_loni);
    }
    put(';');                                      /* 6.0: mode;channel+1;level;squelch;scan;dual;screen */
    put(mode == M_FM ? 'F' : mode == M_CH ? 'C' : 'V');
    put(';');
    bt_dec(rx_channel() ? ch + 1u : (mode == M_VFO || v4_ctx()) ? chan_at(freq) : 0);
    put(';');
    bt_dec(mode == M_FM ? 0 : s_meter_value(rssi));
    put(';');
    bt_dec(sql);
    put(';');
    put(scanning ? '1' : '0');
    put(';');
    put(dual ? '1' : '0');
    put(';');
    bt_dec(in_menu);
    eol();
}

/* ---- update over Bluetooth -----------------------------------------------------------------------
   The computer sends "U<length>,<crc32>"; the radio says OK, copies the routine below into RAM and runs
   it from there with interrupts off, because it rewrites the very flash the firmware runs from. It asks
   for page after page ("N" + 3 hex digits); the computer answers A5 5A, the page number (2 bytes), 1024
   bytes and their CRC32. The program's first page (its start address, which the loader checks) is erased
   first and written last: an update cut off half way leaves the loader waiting for the cable, never a
   half-program that starts. The loader (below 0x08001000) is never touched. Everything the routine uses
   lives inside it: no calls out, no tables, no division (the flash it would read may be blank). */
#define OTA_RAM 0x20002000u                        /* the routine runs here (4 KB) */
#define OTA_B0  0x20003000u                        /* the new first page, kept until the end */
#define OTA_BUF 0x20003400u                        /* the page coming in */
#define OTA_ATTR __attribute__((section(".ota"), always_inline)) static inline
OTA_ATTR void ota_tx(uint32_t c)
{
    while (!(R32(0x4001381Cu) & 0x80u))
        ;
    R32(0x40013828u) = c;
}
OTA_ATTR void ota_hex3(uint32_t v)
{
    for (int32_t sh = 8; sh >= 0; sh -= 4) {
        uint32_t d = (v >> sh) & 15u;
        ota_tx(d < 10u ? '0' + d : 'A' - 10u + d);
    }
}
OTA_ATTR int32_t ota_rx(uint32_t ms)                /* the next byte, or -1 after ms of silence */
{
    for (;;) {
        uint32_t st = R32(0x4001381Cu);
        if (st & 0x0Fu)
            R32(0x40013820u) = 0x0Fu;
        if (st & 0x20u)
            return (int32_t)(R32(0x40013824u) & 0xFFu);
        if (R32(0xE000E010u) & 0x10000u) {         /* a millisecond went by */
            if (!ms)
                return -1;
            ms--;
        }
    }
}
OTA_ATTR uint32_t ota_crc(uint32_t c, const volatile uint8_t *p, uint32_t n)
{
    while (n--) {
        c ^= *p++;
        for (uint32_t k = 0; k < 8u; k++)
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return c;
}
OTA_ATTR uint32_t ota_fwait(void)
{
    for (uint32_t i = 0; i < 0x400000u; i++) {
        uint32_t st = R32(0x4002200Cu);
        if (!(st & 1u))
            return (st & 0x14u) ? 0u : 1u;
    }
    return 0;
}
OTA_ATTR uint32_t ota_erase(uint32_t a)
{
    uint32_t ok;
    if (a < 0x08001000u || a >= 0x0801F000u)       /* never the loader, never the settings */
        return 0;
    R32(0x4002200Cu) = 0x35u;
    if (!ota_fwait())
        return 0;
    R32(0x40022010u) |= 2u;
    R32(0x40022014u) = a;
    R32(0x40022010u) |= 0x40u;
    ok = ota_fwait();
    R32(0x40022010u) &= ~2u;
    return ok;
}
OTA_ATTR uint32_t ota_prog(uint32_t a, const volatile uint8_t *p)   /* one erased page, then compared */
{
    volatile uint16_t *f = (volatile uint16_t *)a;
    uint32_t ok = a >= 0x08001000u && a < 0x0801F000u;
    R32(0x4002200Cu) = 0x35u;
    for (uint32_t i = 0; ok && i < 512u; i++) {
        uint32_t v = p[2u * i] | ((uint32_t)p[2u * i + 1u] << 8);
        if (v == 0xFFFFu)
            continue;
        ok = ota_fwait();
        if (!ok)
            break;
        R32(0x40022010u) |= 1u;
        f[i] = (uint16_t)v;
        ok = ota_fwait();
        R32(0x40022010u) &= ~1u;
    }
    for (uint32_t i = 0; ok && i < 512u; i++)
        ok = f[i] == (uint16_t)(p[2u * i] | ((uint32_t)p[2u * i + 1u] << 8));
    return ok;
}
OTA_ATTR void ota_lcd(uint32_t b, uint32_t dc)       /* one byte to the screen: command (dc 0) or data */
{
    R32(GPIOC + BRR) = LCD_CS;
    R32(GPIOC + (dc ? BSRR : BRR)) = LCD_DC;
    R32(GPIOC + BRR) = LCD_WR;
    R16(GPIOB + ODR) = (uint16_t)((R16(GPIOB + ODR) & 0x00FFu) | (b << 8));
    __asm__ volatile("nop");
    R32(GPIOC + BSRR) = LCD_WR;
    R32(GPIOC + BSRR) = LCD_CS;
}
OTA_ATTR void ota_bar(uint32_t w, uint32_t color)   /* the progress bar, 20..220 x 200..213 */
{
    if (!w)
        return;
    ota_lcd(0x2A, 0); ota_lcd(0, 1); ota_lcd(20, 1); ota_lcd(0, 1); ota_lcd(19u + w, 1);
    ota_lcd(0x2B, 0); ota_lcd(0, 1); ota_lcd(200, 1); ota_lcd(0, 1); ota_lcd(213, 1);
    ota_lcd(0x2C, 0);
    for (uint32_t n = w * 14u; n; n--) {
        ota_lcd(color >> 8, 1);
        ota_lcd(color & 0xFFu, 1);
    }
}
__attribute__((section(".ota"), noinline, used)) void ota_run(uint32_t len, uint32_t crc, uint32_t np, uint32_t step)
{
    volatile uint8_t *b0 = (volatile uint8_t *)OTA_B0, *buf = (volatile uint8_t *)OTA_BUF;
    uint32_t page = 0;
    R32(0x40022000u) &= ~0x10u;                    /* as the loader does: no prefetch while flash is written */
    if (R32(0x40022010u) & 0x80u) {
        R32(0x40022004u) = 0x45670123u;
        R32(0x40022004u) = 0xCDEF89ABu;
    }
    for (;;) {
        volatile uint8_t *dst = page ? buf : b0;
        uint32_t n, want = 0, got;
        int32_t c = -1, prev = -1, lo, hi;
        ota_tx('N');
        ota_hex3(page);
        ota_tx('\n');
        for (;;) {                                 /* A5 5A starts a page */
            c = ota_rx(1500);
            if (c < 0 || (prev == 0xA5 && c == 0x5A))
                break;
            prev = c;
        }
        if (c < 0)
            continue;                              /* silence: ask again */
        lo = ota_rx(400);
        hi = ota_rx(400);
        if (lo < 0 || hi < 0 || (uint32_t)(lo | (hi << 8)) != page)
            continue;
        for (n = 0; n < 1028u; n++) {
            c = ota_rx(400);
            if (c < 0)
                break;
            if (n < 1024u)
                dst[n] = (uint8_t)c;
            else
                want |= (uint32_t)c << (8u * (n - 1024u));
        }
        if (n < 1028u)
            continue;
        got = ~ota_crc(0xFFFFFFFFu, dst, 1024u);
        if (got != want)
            continue;                              /* spoiled on the way: ask again */
        if (!ota_erase(0x08001000u + (page << 10)))    /* page 0 too: from now on the loader waits for the cable */
            continue;
        if (page && !ota_prog(0x08001000u + (page << 10), dst)) {
            ota_erase(0x08001000u + (page << 10));
            continue;
        }
        ota_bar(((page + 1u) * step) >> 16, 0x368Bu);
        if (++page < np)
            continue;
        if (ota_prog(0x08001000u, b0)                /* last: the start address */
            && ~ota_crc(0xFFFFFFFFu, (const volatile uint8_t *)0x08001000u, len) == crc) {
            ota_tx('D');
            ota_tx('\n');
            while (!(R32(0x4001381Cu) & 0x40u))
                ;
            for (uint32_t ms = 300; ms; )           /* time for the Bluetooth chip to pass it on */
                if (R32(0xE000E010u) & 0x10000u)
                    ms--;
            R32(0xE000ED0Cu) = 0x05FA0004u;          /* restart: the loader starts the new program */
            for (;;)
                ;
        }
        ota_tx('E');                               /* did not check out: all over again */
        ota_tx('\n');
        ota_bar(200, 0x18E3u);
        page = 0;
    }
}
extern const uint32_t __ota_start[], __ota_end[];
static void ota_start(uint32_t len, uint32_t crc)
{
    uint32_t np = (len + 1023u) >> 10, r, step = udiv(200u << 16, np, &r);
    uint32_t *d = (uint32_t *)OTA_RAM;
    bl_wake();                                     /* the progress screen is there to be watched: light back on if the screen had gone dark
                                                      (the update never returns to the loop that would switch it off again) */
    lcd_clear();
    text_c(&F_MED, 120, "Updating", C_TEXT, C_BG);
    text_c(&F_S8, 150, "over Bluetooth", C_DIM, C_BG);
    lcd_rect(18, 198, 204, 18, C_TILE);
    lcd_rect(20, 200, 200, 14, C_BG);
    text_c(&F_S8, 236, "Don't turn the radio off", C_ORNG, C_BG);
    text_c(&F_S8, 256, "It restarts by itself", C_DIM, C_BG);
    for (uint32_t i = 0; i < 200000u && u1q_r != u1q_w; i++)   /* let the OK go out */
        ;
    for (uint32_t i = 0; i < 200000u && !(U_ISR & 0x40u); i++)
        ;
    __asm__ volatile("cpsid i");
    R32(0x40013800u) &= ~0xA0u;                    /* the routine listens and talks without interrupts */
    u1q_on = 0;
    NVIC_ICER = 0xFFFFFFFFu;
    for (const uint32_t *p = __ota_start; p < __ota_end; p++)
        *d++ = *p;
    __asm__ volatile("dsb\n isb");
    ((void (*)(uint32_t, uint32_t, uint32_t, uint32_t))(OTA_RAM + (((uint32_t)ota_run & ~1u) - (uint32_t)__ota_start) + 1u))(len, crc, np, step);
}

static uint32_t bt_num(uint32_t i)                 /* the decimal number in the command from place i */
{
    uint32_t n = 0;
    for (; i < 12u && btl[i] >= '0' && btl[i] <= '9'; i++)
        n = n * 10u + (uint32_t)(btl[i] - '0');
    return n;
}

static void bt_go_home(void)                       /* the computer needs the home screen: back, as a person would */
{
    for (uint32_t i = 0; i < 4u && in_menu != SCR_HOME; i++)
        on_key(K_BACK);
}

static void bt_cmd(void)
{
    ps_kick();
    char c = btl[0];
    uint32_t sane = c == '?' || c == 'S' || c == 'N' || c == 'F' || c == 'K' || c == 'G' || c == 'C' || c == 'U' || c == 'L';
    for (uint32_t i = 1; i < btl_n && sane; i++)
        sane = btl[i] >= 0x20 && btl[i] < 0x7F;
    if (!sane) {                                   /* junk: the speed may be wrong */
        bt_bad++;
        return;
    }
    bt_good++;
    if (bt_ok < 2u) {                              /* two sensible lines at one speed settle it */
        bt_wait = 0;
        if (++bt_ok == 2u && in_menu == SCR_MENU && bt_sub == 1u)
            bt_page_draw();
    }
    if (c == 'L' && in_menu == SCR_HOME) {         /* 8.5: the link, over Bluetooth */
        bt_line('O', "K", 1);
        lk_run(1);
        home_draw();
    } else if (c == '?')
        bt_line('#', "UV32 fw " FW_VER FW_TAG, 99);
    else if (c == 'S')
        bt_status();
    else if (c == 'N') {                           /* N<name>: what the computer sees this module called */
        uint32_t i = 0;
        for (; i < 15u && btl[i + 1u]; i++)
            bt_name[i] = btl[i + 1u];
        bt_name[i] = 0;
        bt_line('O', "K", 1);
        if (in_menu == SCR_MENU)
            menu_draw();
    }
    else if (c == 'F') {                           /* F462562500: go there (VFO) */
        uint32_t hz = 0, r;
        for (uint32_t i = 1; i < 11u && btl[i] >= '0' && btl[i] <= '9'; i++)
            hz = hz * 10u + (uint32_t)(btl[i] - '0');
        if (hz >= 18000000u && hz <= 999000000u)
            bt_go_home();
        if (in_menu == SCR_HOME && hz >= 18000000u && hz <= 999000000u) {
            freq = udiv(hz + 5u, 10, &r);
            set_mode(M_VFO);
            bt_line('O', "K", 1);
            bt_status();
        } else
            bt_line('E', "RR", 2);
    } else if (c == 'K' && btl[1] >= '0' && btl[1] <= '9') {   /* K<n>: key n pressed, as if on the radio */
        uint32_t n = bt_num(1);
        if (n < 20u) {
            bl_wake();
            on_key(n);
            bt_status();
        } else
            bt_line('E', "RR", 2);
    } else if (c == 'G' && btl[1] >= '0' && btl[1] <= '9') {   /* G<n>: channel n of the list (from 0) */
        uint32_t n = bt_num(1);
        if (n < NCHAN && CH(n).f)
            bt_go_home();
        if (in_menu == SCR_HOME && n < NCHAN && CH(n).f) {
            ch = n;
            set_mode(M_CH);
            bt_line('O', "K", 1);
            bt_status();
        } else
            bt_line('E', "RR", 2);
    } else if (c == 'U' && btl[1] >= '0' && btl[1] <= '9') {   /* U<length>,<crc32 hex>: a new program comes next */
        uint32_t len = bt_num(1), crc = 0, i = 1;
        while (i < btl_n && btl[i] != ',')
            i++;
        for (i++; i < btl_n; i++) {
            char h = btl[i];
            crc = (crc << 4) | (uint32_t)(h >= 'a' ? h - 'a' + 10 : h >= 'A' ? h - 'A' + 10 : h - '0');
        }
        if (bt_ok == 2u && len >= 4096u && len <= 0x1E000u && (!batt || batt_bar() >= 6u)) {
            bt_line('O', "K", 1);
            ota_start(len, crc);                   /* does not come back */
        } else
            bt_line('E', "RR", 2);
    } else if (c == 'C') {                         /* C<n>: the channel list, 5 at a time from n */
        uint32_t n = bt_num(1), sent = 0;
        for (; n < NCHAN && sent < 5u; n++) {
            if (!CH(n).f)
                continue;
            puts_("c;");                           /* c;index;number;hz;name;flags */
            bt_dec(n);
            put(';');
            bt_dec(CH(n).num);
            put(';');
            bt_dec(CH(n).f * 10u);
            put(';');
            for (uint32_t j = 0; j < sizeof CH(n).name && CH(n).name[j]; j++)
                put((uint8_t)CH(n).name[j]);
            put(';');
            bt_dec(CH(n).flags);
            eol();
            sent++;
        }
        if (n < NCHAN) {
            puts_("c;more;");
            bt_dec(n);
        } else
            puts_("c;end");
        eol();
    }
}

static __attribute__((noinline)) void bt_tick(void)   /* 9.1: not inlined into the main loop: 44 bytes smaller */
{
    static uint32_t deb;
    uint32_t c = bt_on && ((R16(GPIOA + IDR) >> 14) & 1u);
    if (c != bt_link) {
        if (++deb >= (c ? 25u : 250u)) {           /* on: steady 50 ms; off: half a second (the pin blips) */
            deb = 0;
            bt_route(c);
            if (in_menu == SCR_HOME)
                status_top(mode == M_FM ? 0 : s_level());
            else if (in_menu == SCR_MENU)
                menu_draw();
            bt_line('#', "UV32 fw " FW_VER FW_TAG " Bluetooth", 99);
        }
    } else
        deb = 0;
    if (bt_link && ++bt_wait >= 450u) {            /* about every 1.2 s */
        bt_wait = 0;
        if (bt_ok < 2u) {                          /* no speed yet: the next one */
            bt_ok = 0;
            bt_bi = bt_bi + 1u < sizeof bt_baud / sizeof bt_baud[0] ? bt_bi + 1u : 0;
            u1_speed(bt_brr());
            btl_n = 0;
            if (in_menu == SCR_MENU && bt_sub == 1u)
                bt_page_draw();
        } else if (bt_bad >= 6u && !bt_good) {     /* settled, yet only junk comes in: look again */
            bt_ok = 0;
            if (in_menu == SCR_MENU && bt_sub == 1u)
                bt_page_draw();
        }
        bt_bad = bt_good = 0;
    }
    while (bq_r != bq_w) {
        char ch_ = (char)bq[bq_r & 255u];
        bq_r++;
        if (ch_ == '\n' || ch_ == '\r') {
            if (btl_n) {
                btl[btl_n] = 0;
                bt_cmd();
            }
            btl_n = 0;
        } else if (btl_n < sizeof btl - 1u)
            btl[btl_n++] = ch_;
    }
}



/* ---- satellites: passes worked out by the loader page, shown and followed here ---------------------
   The page puts a table of coming passes into the image before loading (it finds it by "SATP").
   Each pass has nine samples from rise to set: direction, height above the horizon, and how fast the
   distance is changing (for the Doppler shift). The clock is the GPS's. Listen only. */
typedef struct { uint32_t t; uint16_t dur; uint8_t sat, maxel; uint8_t az[9], el[9]; int8_t rr[9]; uint8_t pad; } Pass;
/* 8.5: in the memory chip at SAX_BASE: "SAXB", when made, passes (16 bits), satellites (16 bits), 4 spare;
   then 16 satellites of 24 bytes (name, downlink, uplink, uplink tone number), then the passes. */
#define SAT_PASSES 890u
typedef struct { char name[8]; uint32_t down, up; uint8_t tone, pad[7]; } Sat;
#define ST_S(i) ((const Sat *)xr(SAX_BASE + 16u + (i) * 24u, 24, 2))
#define ST_P(i) ((const Pass *)xr(SAX_BASE + 400u + (i) * 36u, 36, 1))
static uint32_t st_first, st_sel, st_track, st_pass, st_last, st_seen;

/* Seconds since 1970 from the GPS's date and time; 0 if it has not given both yet. */
static uint32_t utc_now(void)
{
    static const uint16_t before[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
    uint32_t y, m, d, days;
    if (!g_time[0] || !g_date[0])
        return 0;
    d = (uint32_t)(g_date[0] - '0') * 10u + (uint32_t)(g_date[1] - '0');
    m = (uint32_t)(g_date[3] - '0') * 10u + (uint32_t)(g_date[4] - '0');
    y = (uint32_t)(g_date[6] - '0') * 10u + (uint32_t)(g_date[7] - '0');
    if (m < 1u || m > 12u || y < 24u)
        return 0;
    days = 10957u + y * 365u + ((y + 3u) >> 2) + before[m - 1u] + (d - 1u) + ((y & 3u) == 0 && m > 2u ? 1u : 0u);
    return days * 86400u + ((uint32_t)(g_time[0] - '0') * 10u + (uint32_t)(g_time[1] - '0')) * 3600u
        + ((uint32_t)(g_time[3] - '0') * 10u + (uint32_t)(g_time[4] - '0')) * 60u
        + (uint32_t)(g_time[6] - '0') * 10u + (uint32_t)(g_time[7] - '0');
}

/* "1h23m" or "12m34s" into ln at `at` */
static void st_span(uint32_t at, uint32_t s)
{
    uint32_t r, a = udiv(s, 3600, &r), b;
    if (a) {
        ln_num(at, a > 99u ? 99u : a, 2, ' ');
        ln[at + 2] = 'h';
        ln_num(at + 3, udiv(r, 60, &b), 2, '0');
        ln[at + 5] = 'm';
    } else {
        ln_num(at, udiv(r, 60, &b), 2, ' ');
        ln[at + 2] = 'm';
        ln_num(at + 3, b, 2, '0');
        ln[at + 5] = 's';
    }
}

static void st_list(void)
{
    uint32_t now = utc_now(), row = 0, n = st_np, woke = xf_wake();
    gps_new = 0;
    ln_clear(21);
    if (!n)
        ln_str(0, "No passes loaded");
    else if (!now)
        ln_str(0, "Waiting for GPS time");
    else
        ln_str(0, "Next passes");
    text(&F_MED, 6, 34, ln, now && n ? C_GREEN : C_FREQ, C_BG);
    for (; now && st_first < n; st_first++) {      /* onwards from last time: the passes are in time order */
        const Pass *p = ST_P(st_first);
        if (p->t + p->dur >= now)
            break;
    }
    for (uint32_t i = st_first; row < 7u; i++, row++) {
        uint32_t sel = row == st_sel, bg = sel ? C_ACCENT : C_BG, fg = sel ? 0x0000u : C_TEXT;
        ln_clear(21);
        const Pass *p = ST_P(i);
        if (now && i < n && p->sat < st_ns) {
            ln_str(0, ST_S(p->sat)->name);
            ln[8] = ' ';
            if (p->t <= now)
                ln_str(9, "NOW");
            else
                st_span(9, p->t - now);
            ln_num(17, p->maxel, 2, ' ');
            ln[19] = 'o';
        } else {
            bg = C_BG;
        }
        text(&F_MED, 6, 62u + row * 26u, ln, fg, bg);
    }
    if (now && n && st_first >= n) {
        ln_clear(21);
        ln_str(0, "All past: get new ones");
        text(&F_MED, 6, 62, ln, C_RED, C_BG);
    }
    if (woke)
        hw_release();
}

static int32_t st_lerp(int32_t a, int32_t b, uint32_t fr)
{
    return a + (((b - a) * (int32_t)fr) >> 8);
}

/* The chosen pass: where to point, how long, and the receive frequency with its Doppler shift. */
static void st_follow(void)
{
    uint32_t woke = xf_wake();
    const Pass *p = ST_P(st_pass);
    const Sat *sa = ST_S(p->sat);
    uint32_t now = utc_now(), x = 0, seg, fr, r, k, f, az, el, down = sa->down;
    if (woke)
        hw_release();
    int32_t rr, a0, a1;
    gps_new = 0;
    if (!now)
        return;
    if (now > p->t)
        x = now - p->t >= p->dur ? 2047u : udiv((now - p->t) * 2048u, p->dur ? p->dur : 1u, &r);
    seg = x >> 8;
    fr = x & 255u;
    rr = st_lerp(p->rr[seg] * 100, p->rr[seg + 1] * 100, fr);
    a0 = p->az[seg];
    a1 = p->az[seg + 1];
    if (a1 - a0 > 90) a0 += 180;                   /* directions are stored halved: 180 is a full turn */
    else if (a0 - a1 > 90) a1 += 180;
    az = (uint32_t)st_lerp(a0 * 2, a1 * 2, fr);
    if (az >= 360u) az -= 360u;
    el = (uint32_t)st_lerp(p->el[seg], p->el[seg + 1], fr);
    k = udiv(down, 49965, &r);
    f = rr >= 0 ? down - udiv((uint32_t)rr * k, 10000, &r) : down + udiv((uint32_t)(-rr) * k, 10000, &r);
    if (f > freq + 30u || freq > f + 30u || st_last == 0) {        /* retune in steps of 300 Hz or more */
        freq = f;
        rf_tune();
        st_last = 1;
    }
    freq_line(freq, 62, C_CYAN);
    ln_clear(21);
    if (now < p->t) {
        ln_str(0, "Rises in");
        st_span(9, p->t - now);
    } else if (now < p->t + p->dur) {
        ln_str(0, "Up now,");
        st_span(8, p->t + p->dur - now);
        ln_str(15, "left");
    } else
        ln_str(0, "Pass is over");
    text(&F_MED, 6, 96, ln, now >= p->t && now < p->t + p->dur ? C_GREEN : C_FREQ, C_BG);
    ln_clear(21);
    ln_str(0, "Point");
    ln_num(6, az, 3, '0');
    ln_str(10, wind8[udiv(az * 2u + 45u, 90, &r) & 7u]);
    text(&F_MED, 6, 130, ln, C_TEXT, C_BG);
    ln_clear(21);
    ln_str(0, "Height");
    ln_num(7, el, 2, ' ');
    ln_str(10, "deg   max");
    ln_num(19, p->maxel, 2, ' ');
    text(&F_MED, 6, 156, ln, C_TEXT, C_BG);
    ln_clear(21);
    ln_str(0, "Shift");
    ln[6] = rr > 0 ? '-' : '+';
    k = freq > down ? freq - down : down - freq;
    ln_num(7, udiv(k, 100, &r), 2, ' ');
    ln[9] = '.';
    ln[10] = (char)('0' + udiv(r, 10, &r));
    ln_str(12, "kHz");
    text(&F_MED, 6, 182, ln, C_DIM, C_BG);
}

static void st_open(void)
{
    if (mode == M_FM)
        set_mode(before_fm);
    in_menu = SCR_SAT;
    st_track = st_sel = 0;
    if (!gps_on)
        gps_start();
    tool_bar("SATELLITES");
    hint(6, 267, "up/down: choose");
    hint(6, 284, "OK: follow that pass");
    hint(6, 301, "back: exit");
    st_list();
}

static void st_key(uint32_t k)
{
    if (st_track) {
        if (k == K_BACK) {
            st_open();
        }
        return;
    }
    if (k == K_BACK)
        tool_close();
    else if (k == K_UP || k == K_DOWN) {
        st_sel = k == K_DOWN ? (st_sel < 6u ? st_sel + 1u : 0) : (st_sel ? st_sel - 1u : 6u);
        st_list();
    } else if (k == K_OK && utc_now() && st_first + st_sel < st_np) {
        st_pass = st_first + st_sel;
        st_track = 1;
        st_last = 0;
        scanning = 0;
        set_mode(M_VFO);
        in_menu = SCR_SAT;
        tool_bar("SATELLITES");
        ln_clear(21);
        {
            const Sat *sa = ST_S(ST_P(st_pass)->sat);
            ln_str(0, sa->name);
        }
        text(&F_MED, 6, 34, ln, C_ACCENT, C_BG);
        hint(6, 284, "Listen only. Tunes itself.");
        hint(6, 301, "back: pass list");
        st_follow();
    }
}


/* One 16 ms key-scan step of the screen-light timer. active: a key is down. */
static void bl_time_tick(uint32_t active)
{
    static const uint16_t bl_lim[6] = { 1875, 3750, 0, 937, 313, 625 };   /* in key scans of 16 ms */
    uint32_t lim;
    if (active) {
        bl_idle = 0;
        return;
    }
    lim = bl_lim[bl_i < 6u ? bl_i : 0];
    if (!lim || bl_dark || in_menu == SCR_SPEC || in_menu == SCR_RANGE
        || in_menu == SCR_FLAP || in_menu == SCR_GPS || in_menu == SCR_SAT)
        return;
    if (is_open)
        bl_idle = 0;
    else if (++bl_idle >= lim) {
        bl_dark = 1;
        bl_dim = 0;
        bl_off();
    } else if (!bl_dim && bl_idle >= (lim > 313u ? lim - 313u : lim >> 1)) {
        bl_dim = 1;                                /* dim to 10 % for the last five seconds */
        bl_dim_on();
    }
}

#if WX_PAGER
#include "pager_app.h"
#endif

/* ---- app launcher: two pages of tiles ------------------------------------------------------------- */
static uint32_t app_i;
#include "icons.h"
static const struct { char name[8]; uint16_t color; } apps[] = {           /* label, icon colour; 10.3: removed apps keep their index as an empty slot */
    {"RADIO", C_BLUE}, {"SCOPE", C_GREEN}, {"", 0}, {"SCAN", C_RED}, {"", 0}, {"DUAL", C_ORNG},
    {"FM", C_BLUE}, {"GPS", C_BLUE}, {"SETUP", C_DIM}, {"RANGE", C_PURP}, {"CLOSE", C_CYAN},
    {"", 0}, {"", 0},
    {"SAT", C_ORNG}, {"", 0}, {"COMPASS", C_RED}, {"", 0}, {"REPEAT", C_CYAN}, {"COUNTER", C_ORNG}, {"CLOCK", C_BLUE}, {"TOOLS", C_DIM}
#if WX_PAGER
    , {"PAGER", C_PURP}
#endif
};

static void draw_icon(uint32_t i, uint32_t x, uint32_t y, uint32_t fg, uint32_t bg)
{
    for (uint32_t row = 0; row < 24; row++) {
        uint32_t start = 0, on = 0;
        for (uint32_t c = 0; c <= 24; c++) {
            uint32_t bit = c < 24u && ((app_icons[i][row * 3u + (c >> 3)] >> (7u - (c & 7u))) & 1u);
            if (bit && !on) { start = c; on = 1; }
            if (!bit && on) { lcd_rect(x + start, y + row, c - start, 1, fg); on = 0; }
        }
    }
    (void)bg;
}
#define NAPPS (sizeof apps / sizeof apps[0])
static uint32_t icon_px(uint32_t g, uint32_t r, uint32_t c)   /* menu_paint: mark pixel at row r, column c of the 26 x 26 box */
{
    if (g == 255u)                                 /* bt_rune(box + 6, box, 2) */
        return c >= 6u && c < 20u && (bt_mark[r >> 1] & (64u >> ((c - 6u) >> 1)));
    return r >= 1u && r < 25u && c >= 1u && c < 25u && ((app_icons[g][(r - 1u) * 3u + ((c - 1u) >> 3)] >> (7u - ((c - 1u) & 7u))) & 1u);
}


/* iPhone-style springboard: 3 x 3 big icons a page, a dock of 4 (RADIO SCAN GPS SETUP) under them.
   app_i is a position: < NG on the grid (order0[] gives the app), NG + k is dock slot k. */
#include "icons36.h"
#define APG 9u
static const uint8_t order0[] = {                   /* grid apps; SCAN has its place in the dock */
    1, 17, 13,
    6, 5, 15,
#if WX_PAGER
    21, /* the pager adds its own place in this build */
#endif
    9,
    18,
    19, 20, 10
};
#define NG ((uint32_t)sizeof order0)
static uint32_t vis(uint32_t i)                    /* app at grid place i (i = the count) */
{
    return i < NG ? order0[i] : NG;
}
static const uint8_t dock[4] = { 0, 3, 7, 8 };     /* RADIO SCAN GPS SETUP */
static uint32_t app_pg;
static uint32_t app_page(uint32_t i)
{
    uint32_t r;
    return i >= NG ? app_pg : udiv(i, APG, &r);
}
static uint32_t app_of(uint32_t i)
{
    return i >= NG ? dock[i - NG] : vis(i);
}
static uint32_t bg_at(uint32_t y)
{
    return y >= 280u ? C_GROUP : y >= 22u && y < 107u ? C_WALL : C_BG;
}
/* 10.3s: old app index to compact 36px icon row. Only the 12 grid apps use these rows; dock apps use icons.h. */
static const uint8_t icon36_map[] = {0, 0, 0, 1, 0, 2, 3, 0, 0, 4, 1, 0, 5, 6, 0, 7, 0, 8, 9, 10, 11};   /* 10: CLOSE uses the radar mark */
static void draw_icon36(uint32_t i, uint32_t x, uint32_t y, uint32_t fg)
{
#if WX_PAGER
    if (i == 21u) {                                /* PAGER app */
        lcd_rect(x + 3u, y + 7u, 30, 22, fg);
        lcd_rect(x + 6u, y + 10u, 24, 11, C_PURP);
        lcd_rect(x + 20u, y + 24u, 8, 2, C_PURP);
        return;
    }
#endif
    i = i < sizeof icon36_map / sizeof icon36_map[0] ? icon36_map[i] : 0u;
    for (uint32_t row = 0; row < 36; row++) {
        uint32_t start = 0, on = 0;
        for (uint32_t c = 0; c <= 36; c++) {
            uint32_t bit = c < 36u && ((app_icons36[i][row * 5u + (c >> 3)] >> (7u - (c & 7u))) & 1u);
            if (bit && !on) { start = c; on = 1; }
            if (!bit && on) { lcd_rect(x + start, y + row, c - start, 1, fg); on = 0; }
        }
    }
}

static void apps_tile(uint32_t i)
{
    uint32_t a = app_of(i), x, y, sz, r, row, pos, n, bg;
    if (i >= NG) {
        x = 30u + (i - NG) * 50u;
        y = 283;
        sz = 32;
    } else {
        udiv(i, APG, &pos);
        row = udiv(pos, 3, &r);
        x = 14u + r * 76u;
        y = 30u + row * 80u;
        sz = 58;
    }
    bg = bg_at(y);
    rcard(x - 3u, y - 3u, sz + 6u, sz + 6u, i == app_i ? C_TEXT : bg);   /* ring on the chosen one */
    rcard(x - 1u, y - 1u, sz + 2u, sz + 2u, bg);
    rcard(x, y, sz, sz, apps[a].color);
    if (i >= NG)
        draw_icon(a, x + 4u, y + 4u, C_TEXT, apps[a].color);
    else {
        draw_icon36(a, x + 11u, y + 11u, C_TEXT);
        n = slen(apps[a].name);
        text(&F_S8, x + 29u - n * 4u, y + sz + 3u, apps[a].name, C_TEXT, bg_at(y + sz + 3u));
    }
}

static void apps_draw(void)
{
    uint32_t r, pages = udiv(NG + APG - 1u, APG, &r), page = app_page(app_i);
    app_pg = page;
    lcd_clear();
    lcd_rect(0, 22, WIDTH, 85, C_WALL);
    status_top(mode == M_FM ? 0 : s_level());
    in_menu = SCR_APPS;
    for (uint32_t i = page * APG; i < page * APG + APG && i < NG; i++)
        apps_tile(i);
    for (uint32_t p = 0; p < pages; p++) {                             /* page dots */
        uint32_t x = 120u - pages * 7u + p * 14u + 3u, c = p == page ? C_TEXT : C_SEG;
        lcd_rect(x + 1u, 270, 6, 8, c);
        lcd_rect(x, 271, 8, 6, c);
    }
    rcard(18, 280, 204, 39, C_GROUP);                                   /* the dock */
    for (uint32_t k = 0; k < 4u; k++)
        apps_tile(NG + k);
}

static void apps_open(void)
{
    app_i = 0;
    in_menu = SCR_APPS;
    apps_draw();
}

static void apps_launch(uint32_t i)
{
    switch (i) {
    case 1: spec_open(0); break;
    case 3:                                        /* scan from the home screen */
        if (mode == M_FM)
            set_mode(before_fm);
        home_draw();                               /* the readout first: scan_start() puts SCANNING where the name goes */
        scan_start();
        break;
    case 5:
        v4_watch_toggle();                         /* 4VFO watch in the 4VFO grid (Channels or VFO), else the two-side DUAL watch */
        break;
    case 6:
        if (mode == M_FM)
            set_mode(before_fm);
        else {
            before_fm = mode;
            set_mode(M_FM);
        }
        home_draw();
        break;
    case 7: gps_open(); break;
    case 8:
        menu_i = menu_top = bt_sub = 0;
        in_menu = SCR_MENU;
        menu_draw();
        break;
    case 9: rg_open(); break;
    case 10: cc_open(); break;
    case 13: st_open(); break;
    case 15: gps_open(); gps_show(1); break;      /* compass: the GPS app's compass view */
    case 17: rp_open(); break;
    case 18: fc_open(); break;
    case 19: ck_open(); break;
    case 20: tl_open(); break;
#if WX_PAGER
    case 21: pager_open(); break;
#endif
    default: home_draw(); break;
    }
}

static void apps_pick(uint32_t i)
{
    uint32_t old = app_i, same = app_page(old) == app_page(i);
    app_i = i;
    if (same) {
        apps_tile(old);
        apps_tile(i);
    } else
        apps_draw();
}

static void apps_side(uint32_t right)              /* Left / Right arrow: along the row; past the edge, the next page, same row */
{
    uint32_t r, col, pages = udiv(NG + APG - 1u, APG, &r), page = app_page(app_i), pos, row, t;
    if (app_i >= NG) {                             /* the dock: along its four; past the end, the next / previous page (wraps), */
        r = app_i - NG;                            /* the dock itself stays: the first / last icon */
        if (right ? r < 3u : r > 0u) {
            apps_pick(NG + (right ? r + 1u : r - 1u));
            return;
        }
        app_pg = right ? (page + 1u < pages ? page + 1u : 0) : (page ? page - 1u : pages - 1u);
        app_i = NG + (right ? 0u : 3u);
        apps_draw();
        return;
    }
    pos = app_i - page * APG;
    row = udiv(pos, 3, &col);
    if (right && col < 2u && app_i + 1u < NG)
        t = app_i + 1u;
    else if (!right && col > 0u)
        t = app_i - 1u;
    else {                                         /* the edge: the next / previous page (wraps), same line, first / last column */
        uint32_t np = right ? (page + 1u < pages ? page + 1u : 0) : (page ? page - 1u : pages - 1u);
        t = np * APG + row * 3u + (right ? 0u : 2u);
        if (t >= NG)                               /* no app there (a last page that is not full): the last app */
            t = NG - 1u;
    }
    apps_pick(t);
}

static void apps_key(uint32_t k)
{
    uint32_t page = app_page(app_i), d = k < 20u ? digit_of[k] : 0xFFu;
    if (d == 0u)
        apps_pick((page + 1u) * APG < NG ? (page + 1u) * APG : 0);      /* 0: the next page */
    else if (d <= 9u) {
        if (page * APG + d - 1u < NG) {
            apps_pick(page * APG + d - 1u);
            apps_launch(app_of(app_i));
        }
    } else if (k == K_OK)
        apps_launch(app_of(app_i));
    else if (k == K_BACK)
        home_draw();
    else if (k == K_KNOB_R)                        /* the knob: one app at a time, line by line, as before */
        apps_pick(app_i + 1u < NG + 4u ? app_i + 1u : 0);
    else if (k == K_KNOB_L)
        apps_pick(app_i ? app_i - 1u : NG + 3u);
    else if (k == K_P2)
        apps_side(1);
    else if (k == K_P1)
        apps_side(0);
    else if (k == K_DOWN && app_i < NG) {
        uint32_t r;
        udiv(app_i - page * APG, 3, &r);
        apps_pick(app_i + 3u < NG && app_page(app_i + 3u) == page ? app_i + 3u : NG + r);
    } else if (k == K_DOWN)                        /* down from the dock: nowhere (pages change with left / right) */
        ;
    else if (k == K_UP && app_i < NG && app_i < page * APG + 3u)  /* up from the top row: nowhere */
        ;
    else if (k == K_UP) {
        if (app_i >= NG) {
            uint32_t c = app_i - NG > 2u ? 2u : app_i - NG, base = page * APG, t = base + 6u + c;
            if (t >= NG && t >= base + 3u) {       /* no loop: a loop here compiles to a library divide */
                t -= 3u;
                if (t >= NG && t >= base + 3u)
                    t -= 3u;
            }
            if (t >= NG)                           /* nothing in that column on this page (a last page that is not full):
                                                      up always leaves the dock, to the last app */
                t = NG - 1u;
            apps_pick(t);
        } else if (app_i >= page * APG + 3u)
            apps_pick(app_i - 3u);
    }
}

static void tn_step(uint32_t *p, uint32_t more, uint32_t dcs)
{
    uint32_t v = *p, lo = dcs ? 51u : 1u, hi = dcs ? 50u + NDCS : 50u;
    if (v < lo || v > hi)                          /* from Off (or the other kind): the first or the last */
        v = more ? lo : hi;
    else if (more)
        v = v < hi ? v + 1u : 0;
    else
        v = v > lo ? v - 1u : 0;
    *p = v;
}
static void tn_type(uint32_t *p, uint32_t k, uint32_t dcs)
{
    uint32_t hit = 0;
    tt_v = tt_v * 10u + digit_of[k];
    tt_n++;
    if (dcs && tt_n == 3u)                         /* a DCS code (its digits read as a decimal number) */
        for (uint32_t i = 0; !hit && i < NDCS; i++) {
            uint32_t c = dcs_codes[i];
            if (((c >> 6) & 7u) * 100u + ((c >> 3) & 7u) * 10u + (c & 7u) == tt_v)
                hit = 51u + i;
        }
    for (uint32_t i = 0; !dcs && !hit && tt_n >= 3u && i < 50u; i++)
        if (tone_regs[i][0] == tt_v)               /* tenths of Hz */
            hit = i + 1u;
    if (hit) {
        *p = hit;
        tt_v = tt_n = 0;
    } else if (tt_n >= (dcs ? 3u : 4u))
        tt_v = tt_n = 0;
}
static void bn_name_key(uint32_t k)
{
    uint32_t d = k < 20u ? digit_of[k] : 0xFFu;
    if (k == K_BACK) {
        bn_ren = 0;
        bn_page_draw();
        return;
    }
    if (k == K_OK) {
        bank_name_save(bt_si + 1u, bn_t, bn_n);
        bn_ren = 0;
        bn_page_draw();
        return;
    }
    if (k == K_HASH) {
        if (bn_n)
            bn_n--;
        bn_tap = 0xFF;
        bn_name_draw();
        return;
    }
    if (k == K_STAR) {
        bn_123 ^= 1u;
        bn_tap = 0xFF;
        bn_name_draw();
        return;
    }
    if (d == 0xFFu)
        return;
    if (bn_123) {
        if (bn_n < BANK_NLEN)
            bn_t[bn_n++] = (char)('0' + d);
    } else if (d == bn_tap && bn_n && ck_t - bn_at < 3000u) {
        const char *m = t_taps[d];
        uint32_t j = 0;
        while (m[j] && m[j] != bn_t[bn_n - 1u])
            j++;
        bn_t[bn_n - 1u] = m[j] && m[j + 1u] ? m[j + 1u] : m[0];
    } else if (bn_n < BANK_NLEN)
        bn_t[bn_n++] = t_taps[d][0];
    bn_tap = (uint8_t)d;
    bn_at = ck_t;
    bn_name_draw();
}
static void bn_sub_key(uint32_t k)
{
    if (bn_ren) {
        bn_name_key(k);
        return;
    }
    if (k == K_UP || k == K_DOWN) {
        bt_si = k == K_DOWN ? (bt_si + 1u < BANK_N ? bt_si + 1u : 0u) : (bt_si ? bt_si - 1u : BANK_N - 1u);
        if (bt_si < bn_top)
            bn_top = bt_si;
        else if (bt_si >= bn_top + BN_ROWS)
            bn_top = bt_si - (BN_ROWS - 1u);
        bn_page_draw();
        return;
    }
    if (k == K_BACK) {
        bt_sub = 0;
        bn_ren = 0;
        menu_draw();
        return;
    }
    if (k == K_STAR) {
        uint32_t n = bank_cname(bn_t, bt_si + 1u);
        bn_t[n] = 0;
        bn_n = (uint8_t)n;
        bn_123 = 0;
        bn_tap = 0xFF;
        bn_at = ck_t;
        bn_ren = 1;
        bn_name_draw();
        return;
    }
    if (k == K_HASH) {
        if (!bank_sel)
            return;
        bank_sel = 0;
    } else if (k == K_OK || k == K_P1 || k == K_P2) {
        bank_sel ^= 1u << bt_si;
        bank_sel &= BANK_MASK;
    } else
        return;
    bank_save();
    if (scanning && mode == M_CH) {
        scan_list_build();
        if (!scan_list_any())
            scanning = 0;
    }
    bn_page_draw();
}
static void tn_sub_key(uint32_t k)
{
    uint32_t old = bt_si, dcs = bt_sub == 3u, *p = &vrx;
    if (k == K_UP || k == K_DOWN) {
        bt_si = k == K_DOWN ? (bt_si + 1u < TN_ROWS ? bt_si + 1u : 0) : (bt_si ? bt_si - 1u : TN_ROWS - 1u);
        tt_v = tt_n = 0;
        tn_prow(old);
        tn_prow(bt_si);
        return;
    }
    if (k == K_BACK) {
        bt_sub = 0;
        tt_v = tt_n = 0;
        menu_draw();
        return;
    }
    if (k == K_STAR && dcs) {                      /* 9.0b: normal or inverted codes */
        dcs_inv ^= 1u;
        of_put(DCSI_WORD, dcs_inv + 1u);
        tn_prow(0);
        if (mode != M_FM)
            rf_tune();
        return;
    }
    if (bt_si >= 1u) {
        if (k != K_OK && k != K_P1 && k != K_P2 && k != K_HASH)
            return;
        if (bt_si == 1u)
            tsq ^= 1u;
        else {                                     /* auto detect off: forget what was found */
            at_off ^= 1u;
            at_tone = ad_code = 0;
        }
    } else if (k == K_HASH) {                      /* Off in one press */
        if (dcs ? *p > 50u : (*p && *p <= 50u))
            *p = 0;
        tt_v = tt_n = 0;
    } else if (k == K_OK || k == K_P1 || k == K_P2) {
        tn_step(p, k != K_P1, dcs);
        tt_v = tt_n = 0;
    } else if (digit_of[k] != 0xFFu)
        tn_type(p, k, dcs);
    else
        return;
    tn_prow(bt_si);
    if (mode != M_FM)
        rf_tune();
}

static void bt_sub_key(uint32_t k)
{
    uint32_t old = bt_si;
    if (k == K_UP || k == K_DOWN) {
        bt_si = k == K_DOWN ? (bt_si + 1u < BT_ROWS ? bt_si + 1u : 0) : (bt_si ? bt_si - 1u : BT_ROWS - 1u);
        bt_prow(old);
        bt_prow(bt_si);
    } else if (k == K_BACK) {
        bt_sub = 0;
        menu_draw();
    } else if (k == K_OK || k == K_P1 || k == K_P2) {
        if (bt_si == 0u) {                         /* on / off */
            bt_on ^= 1u;
            if (!bt_on && bt_link)
                bt_route(0);
            bt_power();
            status_top(0);
            bt_prow(0);
            bt_prow(1);
        } else if (bt_si == 3u) {                  /* the live check of the chip */
            bt_check();
            bt_page_draw();
        }
    }
}

/* ---- battery saver -----------------------------------------------------------------------------------
   Settings > Saver: Off, Light, Normal or Deep. After ten quiet seconds on the home screen the radio chip
   sleeps, the factory's own way (its routine 0x0800E078: register 0x30 = 0, 0x37 = 0x1D00), and wakes
   (0x0800E090: 0x37 = 0x9D1F, then the normal receive set-up) for a 100 ms look at a time:
     Light  listen 100 ms, sleep 200 ms
     Normal listen 100 ms, sleep 300 ms (600 ms after two quiet minutes)
     Deep   listen 100 ms, sleep 600 ms (1000 ms after two quiet minutes)
   A key, the knob, the computer or a signal end the naps at once. With dual watch the wake windows
   alternate between the two sides; with 4VFO watch they alternate between the active slot and the next
   watched slot (round-robin, skipping the active, empty and duplicate-frequency slots); with weather alert
   the look runs in wake windows and the radio sleeps between them. Scanning, Pager, monitor, an open
   squelch, a Bluetooth link and the VOR band stay awake. The chip is the largest steady load after the
   screen light; how much this saves is not measured. */
#define PS_IDLE 500u                               /* looks of 20 ms: ten seconds */
#define PS_WIN  4u                                 /* looks after the skipped one: five listens, about 100 ms of listening */
static void wx_end(void);
static uint32_t other_freq(void);
static void ps_wake(void);
static uint32_t ps_nap(void)
{
    uint32_t deep = (uint32_t)(up_s - ps_t0) >= 120u;   /* two quiet minutes: a deeper sleep stage */
    if (saver_lv == 1u)
        return 10u;                                /* Light: 200 ms */
    if (saver_lv == 2u)
        return deep ? 30u : 15u;                   /* Normal: 300 ms, then 600 ms */
    return deep ? 50u : 30u;                       /* Deep: 600 ms, then 1000 ms */
}
static void ps_reset(void)
{
    ps_idle = 0;
    ps_t0 = up_s;
    ps_win = 0;
    ps_skip = 0;
    ps_alt = 0;
    ps_watch_look = 0;
}
static void ps_watch_start(uint32_t f)              /* a saver wake window on another side or slot */
{
    ps_watch_look = 1;
    dw_phase = 1;
    dw_hit = 0;
    dw_cnt = 0;
    if (sq_fac)
        ps_win = 6u;                               /* Factory: the chip needs six looks to decide */
    rf_hop(f);
    if (sq_fac)
        sq_set(f);
}
static void ps_wake(void)
{
    rf_wake_word();
    rf_tune();
    ps_sleep = 0;
    ps_skip = 1;                                   /* the first look after waking is left out: readings settle */
    ps_win = PS_WIN;
    ps_watch_look = 0;
    w4_cnt = w4_hit = 0;                           /* a wake never starts with a stale normal-watch look */
    if (wx_ph)                                     /* weather look: back on its channel and tone detector */
        wx_restore();
    else if (dual && !v4_ctx() && ps_alt && other_freq() != rxf())   /* dual watch: this window is the other side */
        ps_watch_start(other_freq());
    else if (v4_ctx() && v4_watch && home4() && ps_alt) {   /* 4VFO watch: this window is the next watched slot */
        uint32_t s;
        if (v4_next_target(&s)) {
            w4_next = s;
            ps_watch_start(v4_f[s]);
        }
    }
}
static void ps_kick(void)                          /* something happened: fully awake, and for a while */
{
    ps_reset();
    if (ps_sleep)
        ps_wake();                                 /* wake the radio chip before rf_tune() below */
    if (wx_ph)
        wx_end();
}
static uint8_t car_tone;
static __attribute__((noinline)) void ps_step(void)                          /* after every look at the signal (9.1: not inlined: size) */
{
    if (saver_lv == 0 || is_open || mon || !sql || scanning || in_menu != SCR_HOME || bt_link || nentry
        || wx_alarm || t_rxact || mode == M_FM || (freq >= 10800000u && freq < 11800000u)) {
        ps_reset();                                /* 8.0h: awake for the VOR ident */
        return;
    }
    if (ps_idle < PS_IDLE) {
        if (dw_phase && !ps_watch_look)            /* normal watch look: not a saver window */
            return;
        ps_idle++;
        return;
    }
    uint32_t dw_end = 0;
    if (ps_watch_look) {                           /* saver window: a watch look on the other side or slot */
        if (dw_phase)
            dw_end = 1;
        else {
            ps_watch_look = 0;                     /* listen() came back to the active side/slot (or switched) */
            if (sq_fac)
                ps_win = 0;                        /* and the six-look Factory window is done */
        }
    } else if (wx_ph) {                            /* weather alert: the look advances in wake windows */
    } else if (dw_phase) {
        return;                                    /* the normal watch look (not a saver window) */
    } else if (hi || car_tone || (sq_fac && rssi >= sq_op)) {   /* something may be there: up for half a second more at least */
        if (ps_idle > PS_IDLE - 25u)
            ps_idle = PS_IDLE - 25u;
        ps_t0 = up_s;
        return;
    }
    if (ps_win) {
        ps_win--;
        return;
    }
    if (dw_end) {                                  /* window over on the watch side/slot: back to the active one */
        ps_watch_look = 0;
        dw_phase = 0;
        if (v4_ctx())
            w4_cnt = w4_hit = 0;
        rf_hop(rxf());
        if (t_armed)
            t_rx_restart();
        if (sq_fac)
            sq_set(rxf());
        hi = lo = 0;
        if (v4_ctx() && home4() && !bl_dark) {
            draw_home4_tile(w4_next);
            draw_home4_tile(v4_active);
        }
    }
    t_bg_stop();
    rf_sleep();
    ps_sleep = ps_nap();                           /* 20 ms steps */
    if (dual && !wx_ph && !v4_ctx())
        ps_alt ^= 1u;                              /* next wake window: the other side in dual watch */
    else if (!wx_ph && v4_ctx() && v4_watch && home4()) {
        uint32_t s;
        ps_alt = ps_alt ? 0u : (v4_next_target(&s) ? 1u : 0u);   /* active and watched slot windows alternate */
    } else
        ps_alt = 0u;
}

/* ---- weather alert (experimental) --------------------------------------------------------------------
   Settings > WX alert. Every five quiet seconds on the home screen the radio takes a quarter-second look at
   the strongest of the seven NOAA weather channels (162.400 ... 162.550 MHz; chosen at the first look and
   again every half hour) with the chip's tone detector set to 1050 Hz, the tone that opens a weather alert
   (it lasts about ten seconds). The chip finds 1050 Hz as four times a 262.5 Hz sub-tone: register 0x51 bit
   10 with the sub-tone set to 262.5 Hz (0x07 = 262.5 x 20.65), the way the UV-K5 firmware does it. NOT yet
   heard on a real alert. Found: the radio goes to that channel with the squelch open, chimes and says so
   until a key is pressed; the key brings back what was tuned before. */
#define WX_MIN 102u                                /* a weather station counts as heard from this reading up */
static void wx_end(void)
{
    wx_ph = 0;
    rf_tune();
}
static void wx_restore(void)                       /* after a saver nap: weather channel and tone detector back */
{
    if (!wx_ph)
        return;
    rf_hop(wx_tf);
    if (wx_ph == 2u) {
        rf_write(0x51, 0x944A);
        rf_write(0x07, 0x152C);
    }
}
static void wx_dismiss(void)
{
    wx_alarm = 0;
    mon = 0;
    ch = wx_back.ch;
    freq = wx_back.freq;
    wx_last = up_s + 60u;                          /* the same alert is not announced twice */
    set_mode(wx_back.mode);
}
static __attribute__((noinline)) void wx_step(void)                          /* with every look at the signal (9.1: not inlined: size) */
{
    if (!wx_on || wx_alarm)
        return;
    if (!wx_ph) {
        if (is_open || mon || scanning || in_menu != SCR_HOME || dw_phase || w4_phase || nentry
            || (v4_watch && home4()) || (int32_t)(up_s - wx_last) < 5)
            return;
        wx_last = up_s;
        t_bg_stop();
        wx_n = 0;
        if (!wx_f || up_s - wx_at >= 1800u) {      /* choose the channel: the strongest of the seven */
            wx_ph = 1;
            wx_best = 0;
            wx_f = 0;
            wx_tf = 16240000u;
            rf_hop(wx_tf);
        } else {                                   /* the look */
            wx_ph = 2;
            wx_hits = 0;
            wx_tf = wx_f;
            rf_hop(wx_tf);
            rf_write(0x51, 0x944A);
            rf_write(0x07, 0x152C);
        }
        return;
    }
    wx_n++;
    if (wx_ph == 1u) {                             /* two looks a channel: 40 ms for the reading to settle */
        if (wx_n & 1u)
            return;
        uint32_t r = rf_read(0x67) & 0x1FFu, f = 16240000u + (wx_n / 2u - 1u) * 2500u;
        if (r > wx_best) {
            wx_best = r;
            wx_f = f;
        }
        if (wx_n < 14u) {
            wx_tf = f + 2500u;
            rf_hop(wx_tf);
            return;
        }
        wx_at = up_s;
        if (wx_best < WX_MIN) {                    /* none heard: try again in five minutes */
            wx_f = 0;
            wx_at = up_s - 1500u;
        }
        wx_end();
        return;
    }
    if ((rf_read(0x0C) & 0x0400u) && (rf_read(0x67) & 0x1FFu) >= WX_MIN)
        wx_hits++;
    else
        wx_hits = 0;
    if (wx_hits >= 3u) {                           /* the alert tone, three looks in a row */
        uint32_t c = chan_at(wx_f);
        wx_ph = 0;
        wx_back.mode = mode;
        wx_back.ch = ch;
        wx_back.freq = freq;
        bl_wake();
        msg_chime();
        msg_chime();
        wx_alarm = 1;
        mon = 1;
        if (c)
            ch = c - 1u;
        else
            freq = wx_f;
        set_mode(c ? M_CH : M_VFO);
    } else if (wx_n >= 12u)
        wx_end();
}

/* VOR ident (8.0h, experimental): tuned to 108-118 MHz on the home screen, the Morse identifier (1020 Hz,
   about 7 words a minute) is read from the chip's tone detector every 20 ms and shown when complete. */
static uint32_t ck_ok, ck_last;
static uint32_t vo_t;                              /* when the tone last came or went (clock half-ms) */
static __attribute__((noinline)) void vo_step(void)                          /* 9.1: not inlined: size */
{
    static const char mt[] = "??ETIANMSURWDKGOHVF?L?PJBXCYZQ??";
    uint32_t f = rxf(), on, ms;
    if (mode == M_FM || f < 10800000u || f >= 11800000u || !ck_ok) {
        vo_n = vo_code = 0;
        return;
    }
    on = (rf_read(0x0C) >> 10) & 1u;
    ms = (ck_t - vo_t) >> 1;
    if (on == vo_st) {
        uint32_t dot = vo_dot ? vo_dot * 10u : 100u;     /* 8.1c: timing from the station's own dots (a radio showed 90 ms dots, 300 ms dashes) */
        if (!on && ms >= dot * 2u && vo_code > 1u) {          /* the letter is done */
            if (vo_n < 7u)
                vo_txt[vo_n++] = vo_code < 32u ? mt[vo_code] : '?';
            vo_code = 0;
        } else if (!on && ms >= 1500u && vo_n) {                /* the ident is done */
            char b[16] = "VOR ident: ";
            for (uint32_t i = 0; i < vo_n && i < 4u; i++)
                b[11u + i] = vo_txt[i];
            vo_n = 0;
            vo_dot = (uint8_t)(vo_dot + (vo_dot >> 2) > 25u ? 25u : vo_dot + (vo_dot >> 2));   /* let it find the dot again */
            note(b);
        }
        return;
    }
    if (vo_st && ms >= 40u) {                                   /* a dot or a dash has ended */
        uint32_t dot = vo_dot ? vo_dot * 10u : 100u;
        if (ms < dot) {                                         /* a shorter one: the dot is this long */
            uint32_t r;
            vo_dot = (uint8_t)udiv(ms, 10, &r);
        }
        vo_code = (uint8_t)(((vo_code ? vo_code : 1u) << 1) | (ms > dot * 2u));
    }
    if (vo_code >= 64u)
        vo_code = 0;
    vo_st = (uint8_t)on;
    vo_t = ck_t;
}

/* DMR tag (8.1, experimental): a DMR handheld sends in 30 ms bursts with 30 ms gaps, so its signal level
   jumps up and down about 33 times a second; voice FM holds steady. Read every pass of the main loop (2-3 ms)
   while the squelch is open on home: 12 or more jumps of 12 dB in about 300 ms = DMR. */
static void dmr_step(void)
{
    uint32_t r;
    if (!is_open || in_menu != SCR_HOME || mode == M_FM) {
        if (dmr_on) {
            dmr_on = 0;
            draw_info();
        }
        dmr_n = dmr_k = 0;
        return;
    }
    r = rf_read(0x67) & 0x1FFu;
    if (r + 24u < dmr_last || r > dmr_last + 24u)
        dmr_k++;
    dmr_last = (uint16_t)r;
    if (++dmr_n >= 110u) {
        uint32_t on = dmr_k >= 12u;
        if (on != dmr_on) {
            dmr_on = (uint8_t)on;
            draw_info();
        }
        dmr_n = dmr_k = 0;
    }
}

static void rev_toggle(void)                       /* hold Back: listen on the repeater's input */
{
    if (!rev && shifted() == freq) {
        note("No offset");
        return;
    }
    rev ^= 1u;
    rf_tune();
    t_retuned();
    draw_status();
    draw_freq();
    draw_info();
    note(rev ? "Reverse on" : "Reverse off");
}

static void sk_put(uint32_t i, uint32_t on)
{
    volatile const uint16_t *pg = (volatile const uint16_t *)OF_PAGE;
    uint32_t w = pg[511] == OF_MAGIC ? pg[SK_WORD + (i >> 4)] : 0xFFFFu;
    if (i >= 208u)                                 /* 8.4: marks for the first 208 channels only */
        return;
    of_put(SK_WORD + (i >> 4), on ? w & ~(1u << (i & 15u)) : w | (1u << (i & 15u)));
}

/* ---- clock (8.0): a stopwatch and a countdown timer that rings, kept by timer 2 (2000 counts a
   second, measured against the 1 ms SysTick at start, so it does not depend on the main loop's pace).
   Both keep going when the app is closed; the timer rings anywhere, any key stops it. */
static uint32_t sw_run, sw_from, sw_acc, tm_min, tm_run, tm_end, tm_left, ck_next, ck_rings, ck_tb;
/* 8.0b: timer 2 was not there on this radio. Each general timer is tried in turn (2, 3, 14, 16, 17:
   clock-enable register and bit with it); the first that counts at a believable speed keeps the time.
   What each one counted in 20 ms is kept for the clock app to show when none works. */
static const uint32_t ck_tims[5][3] = { { 0x40000000u, 0x4002101Cu, 0 }, { 0x40000400u, 0x4002101Cu, 1 }, { 0x40002000u, 0x4002101Cu, 8 },
                                        { 0x40014400u, 0x40021018u, 17 }, { 0x40014800u, 0x40021018u, 18 } };
static void ck_init(void)
{
    uint32_t a, d;
    tm_min = 5;
    for (uint32_t i = 0; i < 5u && !ck_ok; i++) {
        uint32_t tb = ck_tims[i][0];
        R32(ck_tims[i][1]) |= 1u << ck_tims[i][2];  /* its clock */
        R32(tb + 0x28) = 63;                       /* the timer clock / 64, measured over 20 ms */
        R32(tb + 0x2C) = 0xFFFFu;
        R32(tb + 0x14) = 1;
        R32(tb + 0x00) = 1;
        (void)SYST_CSR;
        while (!(SYST_CSR & 0x10000u))
            ;
        a = R32(tb + 0x24);
        for (d = 0; d < 20u; d++)
            while (!(SYST_CSR & 0x10000u))
                ;
        d = (R32(tb + 0x24) - a) & 0xFFFFu;
        R32(tb + 0x00) = 0;
        if (d < 2500u || d > 40000u)               /* not counting (or a strange clock): the next one */
            continue;
        R32(tb + 0x28) = udiv(d * 8u + 2u, 5, &a) - 1u;    /* 2000 counts a second */
        R32(tb + 0x14) = 1;
        R32(tb + 0x00) = 1;
        ck_tb = tb;
        ck_last = R32(tb + 0x24) & 0xFFFFu;
        ck_ok = 1;
    }
}
static __attribute__((noinline)) void ck_poll(void)   /* 9.1: not inlined into the main loop: 44 bytes smaller */
{
    uint32_t c;
    if (!ck_ok)
        return;
    c = R32(ck_tb + 0x24) & 0xFFFFu;
    ck_t += (c - ck_last) & 0xFFFFu;               /* half milliseconds since start */
    ck_last = c;
    if (tm_run && (int32_t)(ck_t - tm_end) >= 0) {
        tm_run = 0;
        tm_left = 0;
        ck_ring = 1;
        ck_rings = 0;
        ck_next = ck_t;
        bl_wake();
        note("Timer done");
    }
    if (ck_ring && (int32_t)(ck_t - ck_next) >= 0) {
        msg_chime();
        ck_next = ck_t + 3000u;
        if (++ck_rings >= 20u)                     /* about a minute, then it gives up */
            ck_ring = 0;
    }
}
static void mlp_step(void)                         /* 10.4scan: once a second, the hop rate and pass time */
{
    uint32_t dt, r, n;
    mlp_n++;
    if (!ck_ok)
        return;
    dt = ck_t - mlp_t;
    if (dt < 2000u)                                /* 2000 half-ms counts: one second */
        return;
    n = mlp_n - mlp_p;
    if (!n || dt > n * 1000u) {                    /* a gap (Pager, long stall): start a new window */
        mlp_t = ck_t;
        mlp_h = scan_hops;
        mlp_p = mlp_n;
        return;
    }
    mlp_hps10 = udiv((scan_hops - mlp_h) * 20000u, dt, &r);   /* hops/s, tenths */
    mlp_pcs = udiv(dt * 50u, n, &r);               /* average pass, hundredths of a ms */
    mlp_t = ck_t;
    mlp_h = scan_hops;
    mlp_p = mlp_n;
    mlp_ok = 1;
}
static void ck_fmt(uint32_t t, uint32_t tenths)     /* half ms -> "mm:ss.t" (or "h:mm:ss") into ln */
{
    uint32_t r, s = udiv(t, 2000, &r), m = udiv(s, 60, &s), h = udiv(m, 60, &m);
    ln_clear(7);                                   /* always 7 wide, so a redraw covers the last one */
    if (h || !tenths) {                            /* the timer always h:mm:ss (up to 1:39:00) */
        ln_num(0, h, 1, ' ');
        ln[1] = ':';
        ln_num(2, m, 2, '0');
        ln[4] = ':';
        ln_num(5, s, 2, '0');
    } else {
        ln_num(0, m, 2, '0');
        ln[2] = ':';
        ln_num(3, s, 2, '0');
        if (tenths) {
            ln[5] = '.';
            ln[6] = (char)('0' + udiv(r, 200, &r));
        }
    }
}
static void ck_big(uint32_t y, uint32_t color)      /* ln in the big font, which has no colon: the digits are drawn
                                                       around the colon cells and the dots put in those (no flicker) */
{
    uint32_t n = 0, x0, st = 0;
    while (ln[n]) n++;
    x0 = (240u - n * 28u) >> 1;
    for (uint32_t i = 0; i <= n; i++)
        if (i == n || ln[i] == ':') {
            uint32_t c = (uint8_t)ln[i];
            ln[i] = 0;
            if (i > st)
                text(&F_BIG, x0 + st * 28u, y, ln + st, color, C_BG);
            if (c == ':') {
                lcd_rect(x0 + i * 28u, y, 28, 52, C_BG);    /* a digit may have been here (h:mm:ss) */
                lcd_rect(x0 + i * 28u + 11u, y + 16u, 6, 6, color);
                lcd_rect(x0 + i * 28u + 11u, y + 34u, 6, 6, color);
            }
            st = i + 1u;
        }
}
static void ck_draw(void)
{
    if (!ck_ok) {                                  /* what each timer counted in 20 ms, for working out why */
        text_c(&F_MED, 100, "No timer on this chip", C_RED, C_BG);
        return;
    }
    ck_fmt(sw_acc + (sw_run ? ck_t - sw_from : 0), 1);
    ck_big(66, sw_run ? C_GREEN : C_TEXT);
    ck_fmt(tm_run ? (int32_t)(tm_end - ck_t) > 0 ? tm_end - ck_t : 0 : tm_left ? tm_left : tm_min * 120000u, 0);
    ck_big(176, tm_run ? C_ORNG : C_TEXT);
}
static void ck_open(void)
{
    in_menu = SCR_CLK;
    lcd_clear();
    status_top(0);
    text_c(&F_MED, 26, "Clock", C_TEXT, C_BG);
    text_c(&F_S8, 48, "Stopwatch", C_DIM, C_BG);
    text_c(&F_S8, 124, "OK: start/stop   *: reset", C_DIM, C_BG);
    text_c(&F_S8, 158, "Timer", C_DIM, C_BG);
    text_c(&F_S8, 234, "#: start/stop  Up/Down: minutes", C_DIM, C_BG);
    text_c(&F_S8, 252, "P1: reset", C_DIM, C_BG);
    text_c(&F_S8, 284, "back: leave (both keep going)", C_DIM, C_BG);
    ck_draw();
}
static void ck_key(uint32_t k)
{
    if (k == K_OK) {                               /* stopwatch */
        if (sw_run)
            sw_acc += ck_t - sw_from;
        else
            sw_from = ck_t;
        sw_run ^= 1u;
    } else if (k == K_STAR && !sw_run)
        sw_acc = 0;
    else if (k == K_HASH) {                        /* timer */
        if (tm_run) {
            tm_left = tm_end - ck_t;
            tm_run = 0;
        } else {
            tm_end = ck_t + (tm_left ? tm_left : tm_min * 120000u);
            tm_run = 1;
        }
    } else if ((k == K_UP || k == K_DOWN) && !tm_run) {
        tm_min = k == K_UP ? (tm_min < 99u ? tm_min + 1u : 99u) : (tm_min > 1u ? tm_min - 1u : 1u);   /* stops at 1 and 99 */
        tm_left = 0;
    } else if (k == K_P1) {                        /* reset: stopped, back to 5:00, even while it runs */
        tm_run = tm_left = 0;
        tm_min = 5;
    }
    else if (k == K_BACK) {
        tool_close();
        return;
    }
    ck_draw();
}

/* ---- frequency counter (8.0, a test of the chip): the radio chip's own counter, as the open UV-K5
   firmware uses it (0x32 = 0x0245 on, 0x0244 off; the answer in 0x0D / 0x0E in 10 Hz steps, 0x0D bit 15
   set while it is still counting). A radio keyed up close is read without knowing where it is. Whether
   this chip has the counter is what this app finds out; the raw words are shown underneath. */
static uint32_t fc_last, fc_same, fc_n;
static void fc_big(uint32_t y, uint32_t v, uint32_t color)   /* v: 10 Hz steps; 146.5200 fits the screen */
{
    if (!v) {
        text_c(&F_BIG, y, "---.----", color, C_BG);
        return;
    }
    uint32_t r, m = udiv(v, 100000, &r);
    ln_clear(8);
    ln_num(0, m, 3, ' ');
    ln[3] = '.';
    ln_num(4, udiv(r, 10, &r), 4, '0');
    text_c(&F_BIG, y, ln, color, C_BG);
}
/* ---- close call: stop on a strong nearby signal and keep a hits list (10.4scan) -------------------
   The same chip frequency scan and steady test as COUNTER: a reading within 18-600 MHz that stays
   within 3 kHz for three counts stops the search, shows the frequency and saves it in an 8-entry
   hits list (newest first) in free words 242-258 of the offsets page, one page write a hit. The list
   survives power off. Up/Down picks a hit (the big readout follows it), OK copies the selected hit
   to the VFO (the COUNTER action), 1-8 copy that row directly, P1 searches again, # clears the list
   and Back leaves. */
#define CC_N 8u                                    /* power of two: slot index uses a mask */
#define CC_HEAD_WORD 242u                          /* head (low byte) and count (high byte) */
#define CC_SLOT_WORD 243u                          /* 2 half-words a hit, nearest 1.25 kHz */
static uint32_t cc_hits[CC_N], cc_live;
static uint8_t cc_n, cc_sel, cc_stop;

static uint32_t cc_round(uint32_t v)
{
    uint32_t r;
    return udiv(v + 62u, 125, &r) * 125u;          /* nearest 1.25 kHz, as the COUNTER copy */
}
static void cc_draw(void)
{
    uint32_t y = 112u;
    tool_bar("CLOSE CALL");
    fc_big(32, cc_stop && cc_n ? cc_hits[cc_sel < cc_n ? cc_sel : 0] : cc_live, cc_stop ? C_GREEN : C_DIM);
    text_c(&F_S8, 88, cc_stop ? "Stopped - hit saved" : "Listening for nearby signal", cc_stop ? C_GREEN : C_DIM, C_BG);
    if (!cc_n)
        text_c(&F_S8, 150, "No hits yet", C_DIM, C_BG);
    for (uint32_t i = 0; i < cc_n && i < CC_N; i++, y += 20u) {
        uint32_t r, m = udiv(cc_hits[i], 100000, &r), bg = i == cc_sel ? C_BLUE : C_BG;
        ln_clear(21);
        ln[0] = (char)('1' + i);
        ln[2] = ' ';
        ln_num(3, m, 3, ' ');
        ln[6] = '.';
        ln_num(7, udiv(r, 10, &r), 4, '0');
        ln_str(12, "MHz");
        if (i == cc_sel)
            lcd_rect(4, y - 1u, 232, 19, C_BLUE);
        text(&F_S8, 8, y, ln, C_TEXT, bg);
    }
    hint(6, 278, "OK/1-8: listen  Up/Down: pick");
    hint(6, 297, "#: clear list  back: exit");
}
static void cc_load(void)
{
    volatile const uint16_t *pg = (volatile const uint16_t *)OF_PAGE;
    uint32_t hdr, head, cnt;
    cc_n = 0;
    if (pg[511] != OF_MAGIC)
        return;
    hdr = pg[CC_HEAD_WORD];
    head = hdr & 0xFFu;
    cnt = hdr >> 8;
    if (head >= CC_N || cnt > CC_N)
        return;
    for (uint32_t i = 0; i < cnt; i++) {
        uint32_t slot = (head + CC_N - 1u - i) & (CC_N - 1u);
        uint32_t f = pg[CC_SLOT_WORD + slot * 2u] | ((uint32_t)pg[CC_SLOT_WORD + slot * 2u + 1u] << 16);
        if (f < 1800000u || f > 60000000u)
            break;
        cc_hits[cc_n++] = f;
    }
}
static void cc_hit(uint32_t v)
{
    uint32_t f = cc_round(v), i;
    cc_stop = 1;
    for (i = 0; i < cc_n; i++)
        if (cc_hits[i] == f) {
            cc_sel = (uint8_t)i;                   /* already in the list */
            cc_draw();
            return;
        }
    {
        volatile const uint16_t *pg = (volatile const uint16_t *)OF_PAGE;
        uint32_t head = 0, cnt = 0, wi[3], wv[3];
        if (pg[511] == OF_MAGIC) {
            uint32_t hdr = pg[CC_HEAD_WORD];
            head = hdr & 0xFFu;
            cnt = hdr >> 8;
            if (head >= CC_N || cnt > CC_N)
                head = cnt = 0;
        }
        wi[0] = CC_SLOT_WORD + head * 2u;
        wi[1] = wi[0] + 1u;
        wi[2] = CC_HEAD_WORD;
        head = (head + 1u) & (CC_N - 1u);
        if (cnt < CC_N)
            cnt++;
        wv[0] = f & 0xFFFFu;
        wv[1] = f >> 16;
        wv[2] = (cnt << 8) | head;
        of_write(wi, wv, 3u);                      /* slots and header in one page update */
    }
    if (cc_n < CC_N)
        cc_n++;
    for (i = cc_n - 1u; i > 0u; i--)
        cc_hits[i] = cc_hits[i - 1u];
    cc_hits[0] = f;
    cc_sel = 0;
    cc_draw();
}
static void cc_listen(uint32_t f)
{
    tool_close();                                  /* chip counter off, the receive path back, home */
    freq = f;                                      /* already nearest 1.25 kHz */
    set_mode(M_VFO);
}
static void cc_resume(void)
{
    cc_stop = 0;
    cc_live = 0;
    fc_last = fc_same = fc_n = 0;
    rf_write(0x32, 0x0244);
    rf_write(0x32, 0x0245);
    cc_draw();
}
static void cc_clear(void)
{
    cc_n = cc_sel = cc_stop = 0;
    cc_live = 0;
    fc_last = fc_same = fc_n = 0;
    of_put(CC_HEAD_WORD, 0);
    rf_write(0x32, 0x0244);
    rf_write(0x32, 0x0245);
    cc_draw();
}
static void cc_key(uint32_t k)
{
    if (k == K_BACK)
        tool_close();
    else if (k == K_OK) {
        if (cc_n)
            cc_listen(cc_hits[cc_sel < cc_n ? cc_sel : 0]);
    } else if (k == K_UP || k == K_DOWN) {
        if (cc_n) {
            cc_sel = k == K_DOWN ? (cc_sel + 1u < cc_n ? cc_sel + 1u : 0) : (cc_sel ? cc_sel - 1u : (uint8_t)(cc_n - 1u));
            cc_draw();
        }
    } else if (k == K_P1)
        cc_resume();
    else if (k == K_HASH)
        cc_clear();
    else if (k < 20u && digit_of[k] >= 1u && digit_of[k] <= CC_N) {
        uint32_t d = digit_of[k] - 1u;
        if (d < cc_n)
            cc_listen(cc_hits[d]);
    }
}
static void cc_open(void)
{
    t_bg_stop();                                   /* the frequency counter takes the radio chip */
    if (mode == M_FM)
        set_mode(before_fm);
    scanning = 0;
    if (is_open)
        squelch(0);
    in_menu = SCR_CC;
    fc_last = fc_same = fc_n = 0;
    cc_live = 0;
    cc_sel = cc_stop = 0;
    cc_load();
    cc_draw();
    rf_write(0x32, 0x0244);
    rf_write(0x32, 0x0245);
}
static void fc_update(void)
{
    uint32_t hi = rf_read(0x0D), lo = rf_read_up(0x0E);
    if (in_menu == SCR_FC && !bl_dark) {
        ln_clear(26);
        ln_str(0, "0D ");
        ln_str(9, "0E ");
        for (uint32_t i = 0; i < 4u; i++) {
            ln[6 - i] = "0123456789ABCDEF"[(hi >> (4 * i)) & 15u];
            ln[15 - i] = "0123456789ABCDEF"[(lo >> (4 * i)) & 15u];
        }
        text_c(&F_S8, 200, ln, C_DIM, C_BG);
    }
    if (hi & 0x8000u)                              /* still counting */
        return;
    {
        uint32_t v = ((hi & 0x7FFu) << 16) | lo;
        uint32_t d = v > fc_last ? v - fc_last : fc_last - v;
        fc_same = v && d < 300u ? fc_same + 1u : 0;     /* within 3 kHz of the last answer */
        fc_last = v;
        fc_n++;
        if (v >= 1800000u && v <= 60000000u) {     /* 18 to 600 MHz: worth showing */
            if (in_menu == SCR_FC) {
                if (!bl_dark)
                    fc_big(110, v, fc_same >= 2u ? C_GREEN : C_DIM);
            } else {
                cc_live = v;
                if (!bl_dark)
                    fc_big(32, v, C_DIM);
                if (fc_same >= 2u) {               /* steady for three counts: stop on the hit */
                    bl_wake();                     /* a hit is a signal: full light and restart the timer */
                    cc_hit(v);
                }
            }
        }
        if (!fc_same && !(fc_n & 3u)) {            /* 8.5: nothing steady for four counts: the other receive path.
                                                      The radio has a VHF and a UHF input filter (PC0 / PC3) and only
                                                      the one for the band it is tuned to was open, so a radio keyed
                                                      on 70 cm or GMRS never locked while this one sat on 2 m. */
            uint32_t a = R32(GPIOC + ODR) & RX_A;
            R32(GPIOC + BRR) = RX_A | RX_B;
            R32(GPIOC + BSRR) = a ? RX_B : RX_A;
        }
    }
    rf_write(0x32, 0x0244);                        /* and count again */
    rf_write(0x32, 0x0245);
}
static void fc_open(void)
{
    t_bg_stop();                                   /* the frequency counter takes the radio chip: normal set-up back first */
    if (mode == M_FM)
        set_mode(before_fm);
    scanning = 0;
    if (is_open)
        squelch(0);
    in_menu = SCR_FC;
    fc_last = fc_same = fc_n = 0;
    lcd_clear();
    status_top(0);
    text_c(&F_MED, 26, "Counter", C_TEXT, C_BG);
    text_c(&F_S8, 70, "Key up a radio close by", C_DIM, C_BG);
    text_c(&F_BIG, 110, "---.----", C_DIM, C_BG);
    text_c(&F_S8, 160, "MHz   green: steady", C_DIM, C_BG);
    text_c(&F_S8, 240, "OK when green: copy it", C_DIM, C_BG);
    text_c(&F_S8, 280, "back: leave", C_DIM, C_BG);
    rf_write(0x32, 0x0245);
}

static uint32_t hw_save[5];                       /* port A mode, pulls, levels, speed, alternate functions before the chip was woken */
static void hw_release(void)
{
    if (!xf_ok)
        return;
    xf_cs(1);                                     /* deep power-down, the way it was found asleep */
    xf_byte(0xB9);
    xf_cs(0);
    R32(SPI1_BASE + 0x00) = 0;
    R32(0x40021018u) &= ~(1u << 12);              /* SPI1 clock off */
    R32(GPIOA + 0x14) = (R32(GPIOA + 0x14) & ~((0xFu << 5) | (1u << 15))) | (hw_save[2] & ((0xFu << 5) | (1u << 15)));
    R32(GPIOA + 0x20) = (R32(GPIOA + 0x20) & ~(0xFFFu << 20)) | (hw_save[4] & (0xFFFu << 20));
    R32(GPIOA + 0x08) = (R32(GPIOA + 0x08) & ~((0xFFu << 10) | (3u << 30))) | (hw_save[3] & ((0xFFu << 10) | (3u << 30)));
    R32(GPIOA + 0x0C) = (R32(GPIOA + 0x0C) & ~((0xFFu << 10) | (3u << 30))) | (hw_save[1] & ((0xFFu << 10) | (3u << 30)));
    R32(GPIOA + 0x00) = (R32(GPIOA + 0x00) & ~((0xFFu << 10) | (3u << 30))) | (hw_save[0] & ((0xFFu << 10) | (3u << 30)));
    xf_ok = 0;
}

/* ---- TOOLS (8.1) ---------------------------------------------------------------------------------- */
static uint32_t xf_wake(void)                       /* 1 if this call woke the memory chip (and so must put it back) */
{
    if (xf_ok)
        return 0;
    hw_save[0] = R32(GPIOA + 0x00); hw_save[1] = R32(GPIOA + 0x0C); hw_save[2] = R32(GPIOA + 0x14);
    hw_save[3] = R32(GPIOA + 0x08); hw_save[4] = R32(GPIOA + 0x20);
    xf_dead = 0;
    xf_init();
    return 1;
}

/* 8.4: the channel list in the memory chip (see CHX_BASE) */
static void xw_copy(uint32_t to);
static uint32_t ch_mkkey(const Chan *c)             /* 12 bits of the frequency; 0: an empty place */
{
    uint32_t r, k;
    if (!c->f || c->f == 0xFFFFFFFFu)
        return 0;
    k = udiv(c->f, 125, &r) & 0xFFFu;
    return k ? k : 1u;
}
static void chx_init(void)
{
    uint32_t h[3], woke = xf_wake(), n;
    uint8_t *b = (uint8_t *)0x20003300u;
    {
        uint8_t *c = (uint8_t *)h;                 /* 9.0: [2] this radio's DCS level, [6] the crystal trim (see rf_freq) */
        xf_read(0xF210u, c, 7);
        if (xf_dead)
            cal_dcs = 0;
        else {
            if (c[6] <= 16u)
                xt_x = (uint8_t)(c[6] ^ 8u);
            cal_dcs = c[2] >= 8u && c[2] < 0x80u ? c[2] : 0;
        }
    }
    xf_read(JRN_SEC, (uint8_t *)h, 8);              /* 8.5: a change to the list that the power cut short: finish it */
    if (h[0] == 0x4C4E524Au && h[1] >= PIC_BASE && h[1] < 0x200000u && !(h[1] & 0xFFFu) && !xf_dead)
        xw_copy(h[1]);
    xf_read(CHX_BASE, (uint8_t *)h, 8);
    n = h[0] == 0x42584843u && h[1] >= 1u && h[1] <= CHX_MAX ? h[1] : 0;
    for (uint32_t i = 0; i < n; i++)
        CHX_KEY[i] = (uint16_t)ch_mkkey(xr(CHX_BASE + 16u + i * 28u, 28, 3));
    for (uint32_t k = 0; k < 5u; k++)
        CHX_TAG[k] = 0;
    xf_read(RPX_BASE, (uint8_t *)h, 8);             /* 8.5: repeaters, satellites, Studio */
    rp_n = h[0] == 0x42585052u && h[1] <= RPX_MAX ? (uint16_t)h[1] : 0;
    xf_read(SAX_BASE, (uint8_t *)h, 12);
    st_np = st_ns = 0;
    if (h[0] == 0x42584153u && (h[2] & 0xFFFFu) <= SAT_PASSES && (h[2] >> 16) <= 16u) {
        st_np = (uint16_t)h[2];
        st_ns = (uint8_t)(h[2] >> 16);
    }
    stu_fl = 0;
    xf_read(STU_BASE, b, 0xDA);
    if (b[0] == 'W' && b[1] == 'X' && b[2] == 'S' && b[3] == 'T' && b[4] == 1u && crc16x(b, 0xD8) == (b[0xD8] | (uint32_t)b[0xD9] << 8)) {
        stu_fl = b[5] | 0x80u;                     /* bit 7: there is a Studio block */
        stu_nj = b[7] <= 16u ? b[7] : 0;
        stu_nc = b[9] <= 8u ? b[9] : 0;
        for (uint32_t k = 0; k < 4u; k++)
            stu_key[k] = b[10u + k];
    }
    {                                              /* 10.4scan: saved FM stations ('FMXB') */
        uint32_t fh[4], fn;
        xf_read(FMX_BASE, (uint8_t *)fh, 16);
        fn = fh[0] == 0x42584D46u && fh[1] >= 1u && fh[1] <= FMX_MAX ? fh[1] : 0;
        if (fn) {
            xf_read(FMX_BASE + 16u, (uint8_t *)fmx, fn * 16u);
            uint32_t good = 0;                     /* stop before an out-of-band record */
            while (good < fn && fmx[good].f >= 875u && fmx[good].f <= 1080u)
                good++;
            fn = good;
        }
        fmx_n = (uint16_t)fn;
    }
    if (woke)
        hw_release();
    chx_n = (uint16_t)n;
    if (xf_dead) {
        chx_n = rp_n = stu_fl = 0;
        st_np = 0;
        fmx_n = 0;
    }
}
static uint32_t lum(uint32_t c)                     /* how bright a colour is: 0 (black) to 439 (white) */
{
    return (c >> 11) * 3u + ((c >> 5) & 63u) * 5u + (c & 31u);
}
static void pal_load(void)                          /* the colours: the built-in ones with the chosen accent, or Studio's */
{
    if (theme == THEME_AU_LIGHT) {
        /* Original WaveX AU light palette, in upstream palette order. */
        static const uint16_t light[PAL_N] = {
            0xD6FD, 0x1082, 0xFFFF, 0x18C3, 0x5AEB, 0x0418,
            0x0360, 0xB800, 0x0418, 0x0418, 0x8BA0, 0xA57B,
            0xA340, 0x5813, 0xBDFB, 0xC67B, 0xA5FB, 0x0418
        };
        for (uint32_t i = 0; i < PAL_N; i++)
            pal[i] = light[i];
        return;
    }
    if (theme == 5u && (stu_fl & 1u)) {
        uint32_t a, b;
        for (uint32_t i = 0; i < PAL_N; i += 9u) {
            const uint16_t *c = xr(STU_BASE + 0x10u + i * 2u, 18, 0);
            for (uint32_t k = 0; k < 9u; k++)
                pal[i + k] = c[k];
        }
        a = lum(pal[3]);
        b = lum(pal[0]);
        if ((a > b ? a - b : b - a) >= 100u)       /* text that can be read on its background */
            return;
    }
    for (uint32_t i = 0; i < PAL_N - 1u; i++)
        pal[i] = pal0[i];
    pal[PAL_N - 1u] = themes[theme < 5u ? theme : 0];
}
static const Chan *chp(uint32_t i)
{
    uint32_t b, k, woke;
    if (!chx_n)
        return &chtab()->c[i < CH_MAX ? i : 0];
    if (i >= chx_n)
        i = 0;
    b = (i >> 4) + 1u;
    for (k = 0; k < 4u; k++)
        if (CHX_TAG[k] == b)
            return &CHX_BLK[k * 16u + (i & 15u)];
    k = CHX_TAG[4]++ & 3u;
    woke = xf_wake();
    xf_read(CHX_BASE + 16u + (b - 1u) * 448u, (uint8_t *)&CHX_BLK[k * 16u], 448);
    if (woke)
        hw_release();
    CHX_TAG[k] = (uint16_t)b;
    return &CHX_BLK[k * 16u + (i & 15u)];
}

/* Heard log: every signal that held the squelch open for a second or more, kept in the memory chip: 64 KB at
   0x170000 (free, see vc_free), 4096 entries of 16 bytes, the oldest 4 KB sector wiped when the log comes round
   to it. The chip is woken for each write and put back into deep power-down at once: left awake it stops the
   power switch working. (From 8.0c, where it was an app of its own.) */
#define HL_BASE 0x170000u
#define HL_N 4096u
struct hl_e { uint16_t seq, dur; uint32_t f, utc; uint16_t rssi, tag; };   /* tag 0x4C48 */
static uint32_t hl_t0, hl_f;
static uint16_t hl_next, hl_seq, hl_top;
static uint8_t hl_known, hl_was;
static void hl_get(uint32_t slot, struct hl_e *e)
{
    xf_read(HL_BASE + slot * 16u, (uint8_t *)e, 16);
}
static void hl_find(void)                           /* where the next entry goes: after the newest */
{
    struct hl_e e;
    uint32_t best = 0xFFFFFFFFu, bs = 0, s, i;
    for (s = 0; s < HL_N; s += 256u) {
        hl_get(s, &e);
        if (e.tag == 0x4C48u && (best == 0xFFFFFFFFu || (int16_t)(e.seq - (uint16_t)best) > 0)) {
            best = e.seq;
            bs = s;
        }
    }
    hl_known = 1;
    if (best == 0xFFFFFFFFu) {
        hl_next = hl_seq = 0;
        return;
    }
    for (i = bs; i < bs + 256u; i++) {
        hl_get(i, &e);
        if (e.tag != 0x4C48u)
            break;
        hl_seq = (uint16_t)(e.seq + 1u);
    }
    hl_next = (uint16_t)(i >= HL_N ? 0 : i);
}
static void hl_add(uint32_t dur)
{
    uint32_t woke = xf_wake(), a;
    struct hl_e e;
    if (!hl_known)
        hl_find();
    a = HL_BASE + hl_next * 16u;
    if (!(a & 0xFFFu)) {                           /* a new sector: wipe it first (the oldest entries go) */
        xf_wren();
        xf_cs(1); xf_byte(0x20); xf_byte(a >> 16); xf_byte(a >> 8); xf_byte(a); xf_cs(0);
        xf_wait(600);
    }
    e.seq = hl_seq;
    e.dur = (uint16_t)(dur > 0xFFFFu ? 0xFFFFu : dur);
    e.f = hl_f;
    e.utc = utc_now();
    e.rssi = hl_pk;
    e.tag = 0x4C48u;
    xf_wren();
    xf_cs(1); xf_byte(0x02); xf_byte(a >> 16); xf_byte(a >> 8); xf_byte(a);
    for (uint32_t i = 0; i < 16u; i++)
        xf_byte(((uint8_t *)&e)[i]);
    xf_cs(0);
    xf_wait(20);
    hl_seq++;
    hl_next = (uint16_t)(hl_next + 1u >= HL_N ? 0 : hl_next + 1u);
    if (woke)
        hw_release();
}
static void hl_draw(void);
static void hl_heard(uint32_t open)                 /* from listen(): the squelch opens or shuts */
{
    if (open) {
        hl_t0 = up_s;
        hl_f = sql && !mon && mode != M_FM ? freq : 0;
    } else if (hl_f && up_s - hl_t0 >= 1u) {
        hl_add(up_s - hl_t0);
        hl_f = 0;
        if (in_menu == SCR_LOG) {
            hl_top = 0;
            hl_draw();
        }
    }
}
static void hl_draw(void)
{
    struct hl_e e;
    uint32_t y = 52, r, m, n = 0;
    lcd_rect(0, 48, WIDTH, 226, C_BG);
    for (uint32_t i = 0; i < 9u; i++, y += 24u) {
        uint32_t slot = hl_next + HL_N * 2u - 1u - hl_top - i;
        udiv(slot, HL_N, &slot);
        hl_get(slot, &e);
        if (e.tag != 0x4C48u || e.f < 1000000u || e.f > 190000000u)
            break;
        ln_clear(21);
        m = udiv(e.f, 100000, &r);
        ln_num(0, m, m >= 1000u ? 4u : 3u, ' ');
        ln[m >= 1000u ? 4 : 3] = '.';
        ln_num(m >= 1000u ? 5u : 4u, udiv(r, m >= 1000u ? 100 : 10, &m), m >= 1000u ? 3u : 4u, '0');
        if (e.utc) {                               /* local time, hh:mm */
            uint32_t t = e.utc + tz_min() * 60u + us_dst() * 3600u - 12u * 3600u, hh, mm;
            udiv(t, 86400, &t);
            hh = udiv(t, 3600, &t);
            mm = udiv(t, 60, &t);
            ln_num(9, hh, 2, '0');
            ln[11] = ':';
            ln_num(12, mm, 2, '0');
        } else {
            ln[10] = '#';
            ln_num(11, hl_top + i + 1u, 4, ' ');
        }
        ln_num(16, e.dur > 999u ? 999u : e.dur, 3, ' ');
        ln[19] = 's';
        text(&F_MED, 4, y, ln, e.rssi >= S_METER_STRONG ? C_GREEN : C_TEXT, C_BG);
        n++;
    }
    if (!n)
        text_c(&F_S8, 140, hl_top ? "No older entries" : "Nothing heard yet", C_DIM, C_BG);
}
static void hl_open(void)
{
    in_menu = SCR_LOG;
    hl_top = 0;
    hl_was = (uint8_t)xf_wake();
    if (!hl_known)
        hl_find();
    lcd_clear();
    status_top(0);
    text_c(&F_MED, 26, "Heard", C_TEXT, C_BG);
    text_c(&F_S8, 284, "Up/Down: older/newer  back", C_DIM, C_BG);
    hl_draw();
}
static void hl_close(void)
{
    if (hl_was)
        hw_release();
    hl_was = 0;
}
static void hl_key(uint32_t k)
{
    if (k == K_DOWN || k == K_UP) {
        if (k == K_DOWN)
            hl_top = (uint16_t)(hl_top + 9u < HL_N ? hl_top + 9u : 0);
        else
            hl_top = (uint16_t)(hl_top >= 9u ? hl_top - 9u : 0);
        hl_draw();
    } else if (k == K_BACK)
        tool_close();
}

/* Morse practice: OK plays five random letters, shown once they have been sent (copy them by ear first);
   * changes the speed. Sound from the speaker only, nothing is transmitted. */
static uint8_t cw_wpm;                            /* 0 = 15 wpm */
#define CW_WPM (cw_wpm ? cw_wpm : 15u)
static void cw_char(uint32_t c)                    /* one letter or digit, then the gap after it */
{
    static const uint8_t mc[36] = {                /* bits from the top: 1 = dash; length in the low 3 bits */
        0x42, 0x84, 0xA4, 0x83, 0x01, 0x24, 0xC3, 0x04, 0x02, 0x74, 0xA3, 0x44, 0xC2, 0x82, 0xE3, 0x64,
        0xD4, 0x43, 0x03, 0x81, 0x23, 0x14, 0x63, 0x94, 0xB4, 0xC4,
        0xFD, 0x7D, 0x3D, 0x1D, 0x0D, 0x05, 0x85, 0xC5, 0xE5, 0xF5 };
    uint32_t r, dot = udiv(1200u, CW_WPM, &r), v, n;
    if (c == ' ') {
        boot_note(0, dot * 4u);
        return;
    }
    v = c >= 'A' && c <= 'Z' ? mc[c - 'A'] : c >= '0' && c <= '9' ? mc[26u + c - '0'] : 0;
    n = v & 7u;
    for (uint32_t i = 0; i < n && !tts_dead; i++) {
        boot_note(700, (v & (0x80u >> i)) ? dot * 3u : dot);
        boot_note(0, dot);
    }
    boot_note(0, dot * 2u);
}
static void cw_play(const char *s)
{
    if (is_open)
        squelch(0);
    spk_radio_wake();
    rf_write(0x30, 0x0000);
    spk_begin(1999u, 1000u);
    tts_dead = 0;
    for (; *s && !tts_dead; s++)
        cw_char((uint8_t)*s);
    spk_end();
}
static void cw_draw(void)
{
    ln_clear(16);
    ln_str(0, "Speed ");
    ln_num(6, CW_WPM, 2, ' ');
    ln_str(9, "wpm");
    lcd_rect(0, 60, WIDTH, 24, C_BG);
    text_c(&F_MED, 60, ln, C_TEXT, C_BG);
}
static void cw_open(void)
{
    in_menu = SCR_CW;
    lcd_clear();
    status_top(0);
    text_c(&F_MED, 26, "Morse", C_TEXT, C_BG);
    cw_draw();
    text_c(&F_S8, 250, "OK: 5 letters to copy", C_DIM, C_BG);
    text_c(&F_S8, 268, "*: speed", C_DIM, C_BG);
    text_c(&F_S8, 286, "back: leave", C_DIM, C_BG);
}
static void cw_key(uint32_t k)
{
    char g[8];
    if (k == K_BACK)
        tl_open();
    else if (k == K_STAR) {
        cw_wpm = (uint8_t)(CW_WPM >= 25u ? 5u : CW_WPM + 5u);
        cw_draw();
    } else if (k == K_OK) {
        uint32_t r;
        lcd_rect(0, 120, WIDTH, 60, C_BG);
        text_c(&F_MED, 130, "listen...", C_DIM, C_BG);
        for (uint32_t i = 0; i < 5u; i++) {
            tick_seed = tick_seed * 1103515245u + 12345u;
            udiv(tick_seed >> 16, 26, &r);
            g[i] = (char)('A' + r);
        }
        g[5] = 0;
        cw_play(g);
        lcd_rect(0, 120, WIDTH, 60, C_BG);
        text_c(&F_MED, 140, g, C_ACCENT, C_BG);
    }
}

/* Registers: the radio chip's registers, read live (nothing is written). Up/Down: eight at a time. */
static uint8_t rg2_at;
static void rg2_draw(void)
{
    static const char hx[] = "0123456789ABCDEF";
    for (uint32_t i = 0; i < 8u; i++) {
        uint32_t r = rg2_at + i, v = rf_read_up(r);
        ln_clear(12);
        ln[0] = hx[r >> 4]; ln[1] = hx[r & 15u]; ln[2] = ':';
        ln[4] = hx[v >> 12]; ln[5] = hx[(v >> 8) & 15u]; ln[6] = hx[(v >> 4) & 15u]; ln[7] = hx[v & 15u];
        text(&F_MED, 60, 56u + i * 26u, ln, C_TEXT, C_BG);
    }
}
static void rg2_open(void)
{
    in_menu = SCR_REG;
    lcd_clear();
    status_top(0);
    text_c(&F_MED, 26, "Registers", C_TEXT, C_BG);
    text_c(&F_S8, 284, "Up/Down: page  OK: read  back", C_DIM, C_BG);
    rg2_draw();
}
static void rg2_key(uint32_t k)
{
    if (k == K_BACK)
        tl_open();
    else {
        if (k == K_DOWN) rg2_at = (uint8_t)((rg2_at + 8u) & 0x7Fu);
        if (k == K_UP) rg2_at = (uint8_t)((rg2_at - 8u) & 0x7Fu);
        rg2_draw();
    }
}

/* 8.3 Radio check: the hardware report goes out over the cable once a second, for wavexradio.com/check. */
static void chk_open(void)
{
    in_menu = SCR_CHK;
    lcd_clear();
    status_top(0);
    text_c(&F_MED, 26, "Radio check", C_TEXT, C_BG);
    text_c(&F_S8, 100, "Plug in the cable, then open", C_TEXT, C_BG);
    text_c(&F_MED, 134, "wavexradio.com/check", C_ACCENT, C_BG);
    text_c(&F_S8, 166, "and click Check my radio.", C_TEXT, C_BG);
    text_c(&F_S8, 284, bt_link ? "Turn Bluetooth off first" : "Sending. Back to stop.", C_DIM, C_BG);
}
static void chk_send(void)
{
    if (bt_link)
        return;
    puts_("#wx fw=" FW_VER " rf=");
    put_hex(rf_read(0), 4);
    puts_(" fm=");
    puts_(fm_dev ? "22" : "60");
    puts_(" flash=");
    put_hex(xf_id(), 6);
    puts_(" batt=");
    bt_dec(batt);
    puts_(" tx=locked hide=0");
    puts_(" gps=");
    put(g_fix ? '1' : '0');
    puts_(" end");
    eol();
}

/* ---- 8.5: changing the channel list on the radio ----------------------------------------------------
   The list in the memory chip is changed a 4 KB sector at a time, and a sector can only be wiped whole. So the
   new sector is first built in a spare one (SCR_SEC), a note of where it belongs goes into another (JRN_SEC),
   and only then is the real one wiped and filled from the spare. If the power goes in the middle, the note is
   found at the next start and the copy is done again: a change is made in full or not at all. */
static void xw_copy(uint32_t to)                    /* the spare sector into its place */
{
    xw_erase(to);
    for (uint32_t o = 0; o < 4096u; o += 256u) {
        xf_read(SCR_SEC + o, XPG, 256);
        xw_page(to + o, XPG, 256);
    }
    xw_erase(JRN_SEC);
}
/* 10.4scan: write the saved FM stations ('FMXB' at 0x1C8000), the same block the My Radio FM Radio
   tab reads and sends. Built in the spare sector first, then copied in with a journal note, so a
   power cut in the middle is finished at the next start (see chx_init). */
static uint32_t fmx_store(void)                    /* 1 = the head reads back after the copy */
{
    uint32_t woke = xf_wake(), o, b, n = 16u + (uint32_t)fmx_n * 16u, rb[4];
    uint32_t h[4] = { 0x42584D46u, fmx_n, 0, 0 }, j[2] = { 0x4C4E524Au, FMX_BASE };
    xw_erase(SCR_SEC);
    for (o = 0; o < 4096u; o += 256u) {
        for (b = 0; b < 256u; b++) {
            uint32_t at = o + b;
            XPG[b] = at < 16u ? ((const uint8_t *)h)[at] : at < n ? ((const uint8_t *)fmx)[at - 16u] : 0xFFu;
        }
        xw_page(SCR_SEC + o, XPG, 256);
    }
    xw_erase(JRN_SEC);
    xw_page(JRN_SEC, (uint8_t *)j, 8);
    xw_copy(FMX_BASE);
    xf_read(FMX_BASE, (uint8_t *)rb, 16);
    uint32_t ok = rb[0] == 0x42584D46u && rb[1] == fmx_n;
    if (woke)
        hw_release();
    return ok;
}
static void xw(uint32_t addr, const uint8_t *d, uint32_t n)   /* n bytes at addr; they may run on into the next sector */
{
    uint32_t woke;
    if (addr < CHX_BASE || addr + n > CHX_END)     /* only ever the channel list */
        return;
    woke = xf_wake();
    while (n) {
        uint32_t sec = addr & ~0xFFFu, k = 4096u - (addr & 0xFFFu), j[2];
        if (k > n)
            k = n;
        xw_erase(SCR_SEC);
        for (uint32_t o = 0; o < 4096u; o += 256u) {
            xf_read(sec + o, XPG, 256);
            for (uint32_t i = 0; i < k; i++)
                if (((addr + i) & 0xF00u) == o)
                    XPG[(addr + i) & 0xFFu] = d[i];
            xw_page(SCR_SEC + o, XPG, 256);
        }
        j[0] = 0x4C4E524Au;                        /* "JRNL" */
        j[1] = sec;
        xw_erase(JRN_SEC);                         /* never add bits to an old note */
        xw_page(JRN_SEC, (uint8_t *)j, 8);
        xw_copy(sec);
        addr += k;
        d += k;
        n -= k;
    }
    if (woke)
        hw_release();
}
/* Change n bytes of channel i, off bytes into its record. A radio still on its built-in list first gets that
   list copied into the chip. Then everything is read afresh. */
static void ch_edit(uint32_t i, uint32_t off, const void *d, uint32_t n)
{
    uint32_t cnt = NCHAN, h[4], woke = xf_wake();
    text_c(&F_MED, 296, "Saving...", C_ORNG, C_BG);
    if (!chx_n) {
        h[0] = 0x42584843u; h[1] = cnt; h[2] = h[3] = 0;
        xw_erase(CHX_BASE);
        for (uint32_t o = 0; o < 16u + cnt * 28u; o += 256u) {
            for (uint32_t b = 0; b < 256u; b++)
                XPG[b] = o + b < 16u ? ((const uint8_t *)h)[o + b] : ((const uint8_t *)chtab()->c)[o + b - 16u];
            xw_page(CHX_BASE + o, XPG, 256);
        }
    }
    xw(CHX_BASE + 16u + i * 28u + off, d, n);
    if (i >= cnt) {
        cnt = i + 1u;
        xw(CHX_BASE + 4u, (const uint8_t *)&cnt, 4);
    }
    if (woke)
        hw_release();
    chx_init();
}

/* The channel menu: hold the top side key (9.0e; the lower one before). Find a channel by typing its name on the keys (2 = A, B or C, as on
   a telephone), save the VFO as a new channel, rename, put the channel in a scan bank, delete it. */
static uint8_t cm_i, cm_st, cm_n, cm_tap, cm_sure, cm_bank, cm_hits, cm_sel, cm_123;
static uint32_t cm_at;
#define CM_T ((char *)0x20003300u)                  /* the name being typed, or the keys of a search */
#define CM_HIT ((uint16_t *)0x20003310u)            /* up to 6 channels found */
static uint32_t cm_digit(uint32_t c)               /* the key a letter sits on */
{
    static const char at[] = "22233344455566677778889999";
    if (c >= 'a' && c <= 'z')
        c -= 32u;
    return c == ' ' ? '0' : c >= 'A' && c <= 'Z' ? (uint32_t)at[c - 'A'] : c;
}
static void cm_find(void)
{
    uint32_t n = 0, woke = xf_wake();
    for (uint32_t i = 0; cm_n && i < NCHAN && n < 6u; i++) {
        const Chan *c;
        if (!ch_key(i))
            continue;
        c = &CH(i);
        for (uint32_t st = 0; st < 12u && c->name[st]; st++) {
            uint32_t k = 0;
            while (k < cm_n && st + k < 12u && cm_digit((uint8_t)c->name[st + k]) == (uint8_t)CM_T[k])
                k++;
            if (k == cm_n) {
                CM_HIT[n++] = (uint16_t)i;
                break;
            }
        }
    }
    cm_hits = (uint8_t)n;
    cm_sel = 0;
    if (woke)
        hw_release();
}
static void cm_draw(void)
{
    static const char *const nm[4] = { "Find channel", "Rename", "Its bank", "Delete" };
    tool_bar(cm_st == 3u ? "FIND" : cm_st ? "NAME" : "CHANNELS");
    if (!cm_st) {
        for (uint32_t i = 0; i < 4u; i++) {
            uint32_t y = 48u + i * 62u, bg = i == cm_i ? C_BLUE : C_TILE, live = mode == M_CH || i != 3u;
            char b[12];
            rcard(16, y, 208, 48, bg);
            text(&F_MED, 26, y + 3u, i == 1u && mode != M_CH ? "Save as channel" : i == 3u && cm_sure ? "Sure? OK again" : nm[i], live ? C_TEXT : C_DIM, bg);
            if (i == 2u && live) {
                bank_name(b, cm_bank);
                text(&F_S8, 26, y + 27u, b, C_TEXT, bg);
            }
        }
        return;
    }
    CM_T[cm_n] = 0;
    rcard(16, 44, 208, 40, C_TILE);
    text(&F_MED, 26, 52, CM_T, C_TEXT, C_TILE);
    lcd_rect(26u + cm_n * 11u, 76, 10, 2, C_ACCENT);
    if (cm_st == 3u) {
        uint32_t woke = xf_wake();
        for (uint32_t r = 0; r < cm_hits; r++) {
            const Chan *c = &CH(CM_HIT[r]);
            uint32_t q, bg = r == cm_sel ? C_BLUE : C_BG;
            ln_clear(21);
            ln_str(0, c->name);
            ln_num(12, udiv(c->f, 100000, &q), 3, ' ');
            ln[15] = '.';
            ln_num(16, udiv(q, 10, &q), 4, '0');
            text(&F_MED, 4, 96u + r * 28u, ln, C_TEXT, bg);
        }
        if (woke)
            hw_release();
        hint(6, 268, "Type the name: 2 = A B C ...");
        hint(6, 285, "OK: go there   #: delete");
    } else {
        hint(6, 100, cm_123 ? "Keys type digits." : "2 to 9: letters   0: space");
        hint(6, 117, cm_123 ? "*: letters" : "*: digits   1: . , - /");
        hint(6, 134, "#: delete   OK: save");
    }
    hint(6, 302, "back: channel menu");
}
static void cm_open(void)
{
    if (mode == M_FM) {
        fsv_open();                                /* 10.4scan: save or remove the tuned FM station */
        return;
    }
    in_menu = SCR_CHM;
    cm_i = cm_st = cm_sure = 0;
    cm_bank = mode == M_CH ? CH(ch).bank : (uint8_t)bank_first();
    cm_draw();
}
static void cm_name(void)                           /* straight to the name of a new channel (after copying a radio) */
{
    cm_open();
    cm_i = cm_st = 1;
    cm_n = 0;
    cm_draw();
}
static void cm_save(void)                           /* the name is typed: a new channel from the VFO, or the new name */
{
    Chan c;
    uint32_t i, r;
    for (i = cm_n; i < 12u; i++)
        CM_T[i] = 0;
    if (mode == M_CH) {
        ch_edit(ch, 14, CM_T, 12);
        return;
    }
    for (i = 0; i < NCHAN && ch_key(i); i++)       /* the first empty place, or one more at the end */
        ;
    if (i >= CHX_MAX)
        return;
    c.f = freq;
    c.shift = vfo_shift();
    c.tone = (uint8_t)(vrx && vrx <= 50u ? vrx : (!(vrx > 50u) && at_tone && at_f == freq ? at_tone : 0));
    c.dcs = (uint16_t)(vrx > 50u && vrx <= 50u + NDCS ? dcs_codes[vrx - 51u] : 0);
    if (!c.dcs && !c.tone && ad_code && ad_f == freq)
        c.dcs = (uint16_t)ad_code;
    c.flags = c.dcs ? CH_DCS : 0;
    if (vrx) {                                     /* 9.0: the VFO's receive tone or code (Settings > CTCSS / DCS) goes with it */
        uint32_t rd = rx_dcs();
        if (!rd)
            c.flags |= CH_XT, c.dcs |= (uint16_t)(rx_tone() << 9);
        else if (!c.dcs || rd == c.dcs)
            c.flags |= CH_XT | CH_RXD, c.dcs = (uint16_t)rd;
    }
    c.num = (uint16_t)(i < NCHAN ? CH(i).num : i ? CH(i - 1u).num + 1u : 1u);
    c.bank = cm_bank;
    c.mp = 0;
    if (!cm_n) {                                   /* no name typed: the frequency */
        ln_clear(8);
        ln_num(0, udiv(freq, 100000, &r), 3, ' ');
        ln[3] = '.';
        ln_num(4, udiv(r, 10, &r), 4, '0');
        for (r = 0; r < 9u; r++)
            CM_T[r] = ln[r];
    }
    for (r = 0; r < 12u; r++)
        c.name[r] = CM_T[r];
    c.name[11] = 0;
    ch_edit(i, 0, &c, 28);
    mode = M_CH;
    ch = i;
}
static void cm_key(uint32_t k)
{
    uint32_t d = k < 20u ? digit_of[k] : 0xFFu, go = 0;
    if (!cm_st) {
        if (k == K_BACK) {
            if (mode == M_CH && cm_bank != CH(ch).bank)
                ch_edit(ch, 26, &cm_bank, 1);
        } else if (k == K_UP || k == K_DOWN) {
            do
                cm_i = (uint8_t)(k == K_DOWN ? (cm_i < 3u ? cm_i + 1u : 0) : (cm_i ? cm_i - 1u : 3u));
            while (mode != M_CH && cm_i == 3u);
            cm_sure = 0;
            cm_draw();
            return;
        } else if (k == K_OK || k == K_P1 || k == K_P2) {
            if (cm_i == 0u) {
                cm_st = 3;
                cm_n = cm_hits = 0;
            } else if (cm_i == 1u) {
                cm_st = 1;
                cm_n = 0;
                if (mode == M_CH)
                    for (const char *q = CH(ch).name; cm_n < 11u && q[cm_n]; cm_n++)
                        CM_T[cm_n] = q[cm_n];
                cm_tap = 0xFF;
            } else if (cm_i == 2u)
                cm_bank = (uint8_t)(k == K_P1 ? (cm_bank ? cm_bank - 1u : BANK_N) : (cm_bank < BANK_N ? cm_bank + 1u : 0));
            else if (!cm_sure)
                cm_sure = 1;
            else {
                uint32_t live = 0, z = 0;
                for (uint32_t i = 0; i < NCHAN; i++)
                    live += ch_key(i) != 0;
                if (live > 1u)                     /* the last channel stays */
                    ch_edit(ch, 0, &z, 4);
                k = K_BACK;
            }
            if (k != K_BACK) {
                cm_draw();
                return;
            }
        } else
            return;
    } else if (k == K_BACK) {
        cm_st = 0;
        cm_draw();
        return;
    } else if (k == K_HASH) {
        if (cm_n)
            cm_n--;
        cm_tap = 0xFF;
        if (cm_st == 3u)
            cm_find();
        cm_draw();
        return;
    } else if (cm_st == 3u) {
        if (d != 0xFFu && cm_n < 11u) {
            CM_T[cm_n++] = (char)('0' + d);
            cm_find();
        } else if ((k == K_UP || k == K_DOWN) && cm_hits)
            cm_sel = (uint8_t)(k == K_DOWN ? (cm_sel + 1u < cm_hits ? cm_sel + 1u : 0) : (cm_sel ? cm_sel - 1u : cm_hits - 1u));
        else if (k == K_OK && cm_hits) {
            ch = CM_HIT[cm_sel];
            mode = M_CH;
            go = 1;
            k = K_BACK;
        }
        if (k != K_BACK) {
            cm_draw();
            return;
        }
    } else if (k == K_OK) {
        if (cm_st == 1u && mode == M_CH && cm_bank != CH(ch).bank)
            ch_edit(ch, 26, &cm_bank, 1);
        cm_save();
    } else if (k == K_STAR) {                      /* letters or digits */
        cm_123 ^= 1u;
        cm_tap = 0xFF;
        cm_draw();
        return;
    } else if (d != 0xFFu) {                       /* a letter key: again within a second and a half = its next letter */
        if (cm_123) {
            if (cm_n < 11u)
                CM_T[cm_n++] = (char)('0' + d);
        } else if (d == cm_tap && cm_n && ck_t - cm_at < 3000u) {
            const char *m = t_taps[d];
            uint32_t j = 0;
            while (m[j] && m[j] != CM_T[cm_n - 1u])
                j++;
            CM_T[cm_n - 1u] = m[j] && m[j + 1u] ? m[j + 1u] : m[0];
        } else if (cm_n < 11u)
            CM_T[cm_n++] = t_taps[d][0];
        cm_tap = (uint8_t)d;
        cm_at = ck_t;
        cm_draw();
        return;
    } else
        return;
    if (ch_hide(ch))                               /* the current channel was deleted */
        ch_step(1);
    in_menu = SCR_HOME;
    if (go && v4_ctx()) {                          /* Find > OK in the grid: active slot goes to that channel */
        freq = CH(ch).f;
        v4_quiet = 0;
    }
    retune();
    home_draw();
}

/* 10.4scan: save the tuned FM station on the radio or remove a saved one (hold the top side key
   in FM radio). The name defaults to the RDS station name, or "FM 92.5" when RDS is not there;
   it can be typed with the keys. The list is the same FMX block as the My Radio FM Radio tab. */
static uint8_t fsv_st, fsv_n, fsv_tap, fsv_123, fsv_sure;
static char fsv_t[FMX_NAME + 1], fsv_def[FMX_NAME + 1];
static uint32_t fsv_at, fsv_f;
static void fsv_freq(char *out)                     /* "92.5" from fsv_f */
{
    uint32_t r, mhz = udiv(fsv_f, 10, &r), n = 0;
    if (mhz >= 100u)
        out[n++] = (char)('0' + udiv(mhz, 100, &mhz));
    out[n++] = (char)('0' + udiv(mhz, 10, &mhz));
    out[n++] = (char)('0' + mhz);
    out[n++] = '.';
    out[n++] = (char)('0' + r);
    out[n] = 0;
}
static void fsv_default(void)                       /* RDS station name, else "FM 92.5" */
{
    uint32_t n = 0;
    for (uint32_t i = 0; i <= FMX_NAME; i++)
        fsv_def[i] = 0;
    if (rds_ps_ok) {
        uint32_t a = 0, b = 8;
        while (a < b && (rds_ps[a] == ' ' || !rds_ps[a]))
            a++;
        while (b > a && (rds_ps[b - 1u] == ' ' || !rds_ps[b - 1u]))
            b--;
        for (uint32_t i = a; i < b && n < FMX_NAME; i++)
            fsv_def[n++] = rds_ps[i];
    }
    if (!n) {
        fsv_def[n++] = 'F';
        fsv_def[n++] = 'M';
        fsv_def[n++] = ' ';
        fsv_freq(fsv_def + n);
    }
}
static void fsv_draw(void)
{
    char f[16], nm[FMX_NAME + 1];
    tool_bar("FM STATION");
    fsv_freq(f);
    uint32_t n = slen(f);
    f[n] = ' ';
    f[n + 1u] = 'M';
    f[n + 2u] = 'H';
    f[n + 3u] = 'z';
    f[n + 4u] = 0;
    text_c(&F_MED, 44, f, C_TEXT, C_BG);
    if (fsv_st) {                                  /* not saved yet: show and edit the name */
        rcard(16, 76, 208, 52, C_TILE);
        fsv_t[fsv_n] = 0;
        if (fsv_n)
            text(&F_MED, 26, 90, fsv_t, C_TEXT, C_TILE);
        else
            text(&F_MED, 26, 90, fsv_def, C_DIM, C_TILE);
        lcd_rect(26u + fsv_n * 11u, 114, 10, 2, C_ACCENT);
        text_c(&F_S8, 144, fsv_123 ? "Keys type digits." : "2 to 9: letters   0: space", C_DIM, C_BG);
        text_c(&F_S8, 161, fsv_123 ? "*: letters" : "*: digits   1: . , - /", C_DIM, C_BG);
        text_c(&F_S8, 178, "#: delete   OK: save", C_DIM, C_BG);
        text_c(&F_S8, 195, "OK with no name: default", C_DIM, C_BG);
    } else {                                       /* saved: remove it */
        uint32_t k = fmx_name(nm, fm_preset);
        rcard(16, 76, 208, 64, C_TILE);
        text(&F_MED, 26, 86, k ? nm : "Saved station", C_TEXT, C_TILE);
        char p[5] = { 'P', 0, 0, 0, 0 };
        uint32_t r, q = udiv(fm_preset, 10, &r);
        if (q) {
            p[1] = (char)('0' + q);
            p[2] = (char)('0' + r);
            p[3] = 0;
        } else
            p[1] = (char)('0' + r);
        text(&F_S8, 26, 114, p, C_DIM, C_TILE);
        if (fsv_sure)
            text_c(&F_MED, 164, "Sure? OK again", C_ORNG, C_BG);
        else
            text_c(&F_S8, 168, "OK: remove station", C_DIM, C_BG);
    }
    text_c(&F_S8, 302, "back: cancel", C_DIM, C_BG);
}
static void fsv_open(void)
{
    if (mode != M_FM)
        return;
    fsv_f = fm;
    fsv_sure = 0;
    fsv_n = 0;
    fsv_tap = 0xFF;
    fsv_123 = 0;
    fsv_default();                                 /* before a seek stop clears the RDS name */
    entry = nentry = 0;
    if (fms_dir)
        fms_stop();                                /* fm_preset is then for the station tuned now */
    fsv_st = fm_preset ? 0u : 1u;
    if (fsv_st && fmx_n >= FMX_MAX) {
        note("Station list full");
        return;
    }
    in_menu = SCR_FMSV;
    fsv_draw();
}
static void fsv_save(void)
{
    if (fmx_n >= FMX_MAX)
        return;
    Fmx *r = &fmx[fmx_n];
    uint32_t a = 0, b = fsv_n;
    while (a < b && fsv_t[a] == ' ')
        a++;
    while (b > a && fsv_t[b - 1u] == ' ')
        b--;
    if (b > a)
        for (uint32_t i = 0; i < FMX_NAME; i++)
            r->name[i] = a + i < b ? fsv_t[a + i] : 0;
    else
        for (uint32_t i = 0; i < FMX_NAME; i++)
            r->name[i] = fsv_def[i];
    r->f = (uint16_t)fsv_f;
    r->flags = r->spare = 0;
    fmx_n++;
    text_c(&F_S8, 240, "Saving...", C_ORNG, C_BG);
    if (!fmx_store()) {                            /* the chip did not take it: undo the append */
        fmx_n--;
        text_c(&F_S8, 240, "Save failed: OK to retry", C_RED, C_BG);
        return;
    }
    fm_preset = fmx_n;                             /* the new station is the last preset */
    fm_mono = 0;
    home_draw();
    note("Station saved");
}
static void fsv_remove(void)
{
    if (!fm_preset)
        return;
    uint32_t i = fm_preset - 1u, at;
    uint8_t keep[sizeof(Fmx)];
    for (uint32_t k = 0; k < sizeof(Fmx); k++)
        keep[k] = ((const uint8_t *)&fmx[i])[k];
    for (at = i; at + 1u < fmx_n; at++) {
        uint8_t *to = (uint8_t *)&fmx[at], *from = (uint8_t *)&fmx[at + 1u];
        for (uint32_t k = 0; k < sizeof(Fmx); k++)
            to[k] = from[k];
    }
    fmx_n--;
    text_c(&F_S8, 240, "Removing...", C_ORNG, C_BG);
    if (!fmx_store()) {                            /* the chip did not take it: put the list back */
        for (at = fmx_n; at > i; at--) {
            uint8_t *to = (uint8_t *)&fmx[at], *from = (uint8_t *)&fmx[at - 1u];
            for (uint32_t k = 0; k < sizeof(Fmx); k++)
                to[k] = from[k];
        }
        for (uint32_t k = 0; k < sizeof(Fmx); k++)
            ((uint8_t *)&fmx[i])[k] = keep[k];
        fmx_n++;
        text_c(&F_S8, 240, "Remove failed: OK to retry", C_RED, C_BG);
        return;
    }
    fm_retune();                                   /* preset gone and Force mono off; RDS stays */
    home_draw();
    note("Station removed");
}
static void fsv_key(uint32_t k)
{
    uint32_t d = k < 20u ? digit_of[k] : 0xFFu;
    if (k == K_BACK) {
        home_draw();
        return;
    }
    if (!fsv_st) {                                 /* saved station: two OK presses remove it */
        if (k == K_OK) {
            if (fsv_sure)
                fsv_remove();
            else {
                fsv_sure = 1;
                fsv_draw();
            }
        }
        return;
    }
    if (k == K_OK) {
        fsv_save();
        return;
    }
    if (k == K_HASH) {
        if (fsv_n)
            fsv_n--;
        fsv_tap = 0xFF;
        fsv_draw();
        return;
    }
    if (k == K_STAR) {                             /* letters or digits */
        fsv_123 ^= 1u;
        fsv_tap = 0xFF;
        fsv_draw();
        return;
    }
    if (d == 0xFFu)
        return;
    if (fsv_123) {
        if (fsv_n < FMX_NAME)
            fsv_t[fsv_n++] = (char)('0' + d);
    } else if (d == fsv_tap && fsv_n && ck_t - fsv_at < 3000u) {
        const char *m = t_taps[d];
        uint32_t j = 0;
        while (m[j] && m[j] != fsv_t[fsv_n - 1u])
            j++;
        fsv_t[fsv_n - 1u] = m[j] && m[j + 1u] ? m[j + 1u] : m[0];
    } else if (fsv_n < FMX_NAME)
        fsv_t[fsv_n++] = t_taps[d][0];
    fsv_tap = (uint8_t)d;
    fsv_at = ck_t;
    fsv_draw();
}

/* The TOOLS app: a list. */
static uint8_t tl_i;
#define TL_N 6u
static void tl_draw(void)
{
    static const char *const nm[TL_N] = { "Heard log", "Morse", "Registers", "Diagnostics", "Radio check", "Website link" };
    for (uint32_t i = 0; i < TL_N; i++) {
        uint32_t y = 56u + i * 44u, bg = i == tl_i ? C_BLUE : C_TILE;
        rcard(16, y, 208, 38, bg);
        text(&F_MED, 30, y + 8u, nm[i], C_TEXT, bg);
    }
}
static void tl_open(void)
{
    in_menu = SCR_TOOLS;
    lcd_clear();
    status_top(0);
    text_c(&F_MED, 26, "Tools", C_TEXT, C_BG);
    tl_draw();
}
static void tl_key(uint32_t k)
{
    if (k == K_BACK)
        tool_close();
    else if (k == K_UP || k == K_DOWN) {
        tl_i = (uint8_t)(k == K_DOWN ? (tl_i + 1u < TL_N ? tl_i + 1u : 0) : (tl_i ? tl_i - 1u : TL_N - 1u));
        tl_draw();
    } else if (k == K_OK) {
        if (tl_i == 0) hl_open();
        else if (tl_i == 1) cw_open();
        else if (tl_i == 2) rg2_open();
        else if (tl_i == 3) diag_open();
        else if (tl_i == 4) chk_open();
        else {
            lk_run(0);
            tl_open();
        }
    }
}

static void on_key(uint32_t k)
{
    if (ck_ring) {                                 /* any key: the timer alarm stops */
        ck_ring = 0;
        return;
    }
    if (wx_alarm) {                                /* any key: the alert has been seen */
        wx_dismiss();
        return;
    }
    watch_cancel_look();                           /* a key while the chip looks at the other side: back here first */
    if (in_menu == SCR_APPS) {
        apps_key(k);
        return;
    }
    if (in_menu == SCR_GPS) {
        if (pe_on)
            pe_key(k);
        else if (k == K_BACK)
            tool_close();
        else if (k == K_OK)
            gps_show(!gps_view);
        else if (k == K_P1) {
            trip = 0;
            gps_new = 1;
        } else if (k == K_P2 && !gps_view)
            pe_open();
        return;
    }
    if (in_menu >= SCR_RANGE) {
        if (in_menu == SCR_RANGE) rg_key(k);
        else if (in_menu == SCR_SAT) st_key(k);
        else if (in_menu == SCR_OFFS) of_key(k);
        else if (in_menu == SCR_RPT) rp_key(k);
        else if (in_menu == SCR_CLK) ck_key(k);
        else if (in_menu == SCR_TOOLS) tl_key(k);
        else if (in_menu == SCR_CHM) cm_key(k);
        else if (in_menu == SCR_BRI) bri_key(k);
        else if (in_menu == SCR_MOFF) moff_key(k);
        else if (in_menu == SCR_DIAG) diag_key(k);
        else if (in_menu == SCR_CC) cc_key(k);
        else if (in_menu == SCR_FMSV) fsv_key(k);
        else if (in_menu == SCR_FC && k == K_OK && fc_same >= 2u && fc_last >= 1800000u && fc_last <= 60000000u) {
            uint32_t r;                            /* 8.5: copy that radio: to the nearest 1.25 kHz, into the VFO; */
            tool_close();                          /* its tone shows up by itself, then the name is asked for */
            freq = udiv(fc_last + 62u, 125, &r) * 125u;
            set_mode(M_VFO);
            note("Keep it keyed");
            cp_due = ck_t + 5000u;
        }
        else if (in_menu == SCR_LOG) hl_key(k);
        else if (in_menu == SCR_CW) cw_key(k);
        else if (in_menu == SCR_REG) rg2_key(k);
        else if (k == K_BACK) tool_close();       /* any screen without keys of its own: back still leaves */
        return;
    }
    if (in_menu > SCR_MENU) {
        tool_key(k, K_BACK, K_OK, K_UP, K_DOWN, K_P1, K_P2);
        return;
    }
    if (in_menu) {
        if (bt_sub == 4u) {
            bn_sub_key(k);
            return;
        }
        if (bt_sub > 1u) {
            tn_sub_key(k);
            return;
        }
        if (bt_sub) {
            bt_sub_key(k);
            return;
        }
        if (k == K_UP || k == K_DOWN) {
            menu_move(k == K_DOWN);
            tt_v = tt_n = 0;
        } else if (k == K_OK || k == K_P2)
            menu_change(1);
        else if (k == K_P1)
            menu_change(0);
        else if (k == K_BACK) {
            set_flush();                           /* 8.5: and the settings, right away */
            v4_flush();
            home_draw();
        }
        return;
    }
    if (fms_dir && k != K_P1 && k != K_P2 && k != K_HASH)
        fms_stop();                                /* 8.5e: any other key stops an FM seek or scan */
    if (k == K_OK) {
        apps_open();
        return;
    }
    if (scanning && mode == M_CH && k == K_P1) {      /* P1 during a channel scan: lock this channel out until power off */
        tsk_set(ch);
        sc_ok[ch >> 3] &= (uint8_t)~(1u << (ch & 7u));
        scan_hold = scan_wait = 0;
        move(1);
        return;
    }
    if (scanning && mode == M_CH && k == K_BACK) {    /* Back during a scan: leave this channel out from now on */
        sk_put(ch, 1);
        sc_ok[ch >> 3] &= (uint8_t)~(1u << (ch & 7u));   /* 9.1: and out of this scan's list */
        scan_hold = scan_wait = 0;
        move(1);
        return;
    }
    if (scanning && (k == K_UP || k == K_DOWN)) {  /* Up or Down during a scan: move on now, the scan goes on */
        scan_hold = scan_wait = 0;
        move(k == K_UP);
        return;
    }
    if (scanning && k != K_HASH) {                /* any other key stops a scan */
        scanning = 0;
        if (disp_mode == DISP_4VFO && mode == M_CH)
            v4_enter();                            /* back to the active 4VFO slot after a channel scan */
        retune();                                  /* 9.1: the full set-up on the channel it stopped on */
        if (home4())
            home_draw();
        else
            draw_status();
    }
    if (k < 20u && digit_of[k] != 0xFFu) {
        uint32_t want;
        entry = entry * 10u + digit_of[k];
        nentry++;
        if (nentry == 1)
            ent_lead = digit_of[k];
        want = mode == M_FM ? (ent_lead >= 8u ? 3u : 4u) : rx_channel() ? 3u : 6u;   /* FM (8.5): 9 2 5 is 92.5, 1 0 1 5 is 101.5
                                                                                   (a leading 0 still works); Channels (not 4VFO): 3 digits */
        if (nentry == 1)
            draw_name();
        if (nentry == want) {
            uint32_t e = entry;
            entry = nentry = 0;
            if (mode == M_FM) {
                if (e >= 875u && e <= 1080u)
                    fm = e;
            } else if (rx_channel()) {
                for (uint32_t i = 0; i < NCHAN; i++)
                    if (CH(i).num == e)
                        ch = i;
                draw_status();
            } else if (wide_rx ? (e >= 14000u && (e < 660000u || (e >= 894000u && e < 1850000u))) : (e >= 100000u && e < 600000u)) {
                uint32_t f = e * 100u, r6, g;      /* 8.6: six digits stop at whole kHz, so 145.712 means 145.7125 and */
                udiv(f, 625u, &r6);                /* 145.718 means 145.71875: take the 6.25 kHz point inside that kHz */
                g = r6 ? f + 625u - r6 : f;
                if (g < f + 100u)
                    f = g;
                freq = f;                         /* 9.0d: and stays in VFO. It jumped to a saved channel on that
                                                      frequency, where the tone or code just set for the VFO (Settings >
                                                      CTCSS / DCS) does not apply: the squelch then opened for anything.
                                                      The channel's name still shows over the frequency. */
            }
            retune();
        } else
            draw_freq();
    } else if (k == K_BACK) {
        uint32_t stepped = !nentry && (mode == M_VFO || v4_ctx());
        if (stepped)                              /* nothing being typed: the back key changes the tuning step */
            step_i = step_i + 1u < NSTEPS ? step_i + 1 : 0;
        entry = nentry = 0;
        draw_freq();
        draw_name();
        if (stepped) {                            /* and says so for a moment */
            ln_clear(21);
            ln_str(0, "Step ");
            ln_str(5, step_name[step_i]);
            sq_note = 90;
            name_put(C_ORNG);
        }
    } else if ((k == K_SIDE0 || k == K_SIDE1) && stu_key[k - K_SIDE0]) {   /* 8.5: Studio gave this key another job */
        side_act(stu_key[k - K_SIDE0]);
    } else if (k == K_SIDE1) {                    /* 9.0e: the top side button (the first under the talk button): channels <-> VFO. Up to 9.0d the lower one did this */
        side_act(0x87u);
    } else if (k == K_SIDE0) {                    /* 9.0e: the lower side button: FM broadcast on and off (it was the top one) */
        if (mode == M_FM)
            set_mode(before_fm);
        else {
            before_fm = mode;
            set_mode(M_FM);
        }
    } else if (k == K_UP || k == K_DOWN)
        move(k == K_UP);
    else if (k == K_OK)
        ;                                          /* handled above: opens the menu */
    else if (k == K_STAR) {                       /* * : next 4VFO slot in 4VFO, else the other side A or B */
        if (disp_mode == DISP_4VFO && (v4_ctx() || mode == M_FM)) {
            if (mode == M_FM)
                set_mode(before_fm);
            v4_cycle();
        } else
            ab_switch();
    }
    else if (mode == M_FM) {                       /* 8.5e: P2 / P1 seek up / down, # scans; again stops */
        if (k == K_P1 || k == K_P2 || k == K_HASH) {
            if (fms_dir) {
                fms_stop();
                note("Stopped");
            } else
                fms_start(k != K_P1, k == K_HASH);
        }
    }
    else if (k == K_HASH) {                       /* # : scan on and off */
        if (scanning) {
            scanning = 0;
            if (disp_mode == DISP_4VFO && mode == M_CH)
                v4_enter();                        /* back to the active 4VFO slot after a channel scan */
            retune();                              /* 9.1: the full set-up on the channel it stopped on */
            if (home4())
                home_draw();
        } else
            scan_start();
        draw_status();
    }
    else if (k == K_P1 || k == K_P2) {
        if (k == K_P2 && sql < 9u) sql++;
        if (k == K_P1 && sql > 0u) sql--;
        if (sq_fac)
            sq_set(rxf());
        mon = 0;
        draw_status();
        ln_clear(21);                              /* say it plainly for a moment where the name is */
        if (home4()) {
            if (sql) {
                ln_str(0, "Squelch ");
                ln[8] = (char)('0' + sql);
                ln[9] = '/';
                ln[10] = '9';
            } else
                ln_str(0, "Squelch open");
        } else {
            ln_str(0, "Squelch  ");
            ln[9] = (char)('0' + sql);
            ln_str(11, sql ? "of 9" : "open");
        }
        sq_note = 90;
        name_put(C_ORNG);
    }
}

/* Signal strength, squelch and scanning: called every 20 ms outside FM broadcast (a scan: every 8 ms). */
static uint32_t other_freq(void)
{
    return other.mode == M_CH ? CH(other.ch).f : other.freq;
}

/* FM watch: while FM broadcast plays, the radio chip listens on the side shown below the FM card (its
   frequency only, no tone check). When somebody talks there the music is muted (the FM chip stays tuned)
   and their voice plays; about 2.5 s after they stop, the music comes back. Settings > FM watch. */
static uint32_t other_freq(void);
static void fm_watch_arm(void)
{
    fmw_open = fmw_hi = fmw_lo = fmw_hold = 0;
    if (fmw_off) {
        if (!fm_sleep) {                           /* fm_on() normally slept it already */
            rf_sleep();
            fm_sleep = 1;
        }
        return;
    }
    if (fm_sleep) {                                /* turning FM watch on after a full sleep */
        rf_wake_word();
        fm_sleep = 0;
    }
    rf_tune();                                     /* receive set-up, then the other side's frequency */
    rf_hop(other_freq());
    if (sq_fac)
        sq_set(other_freq());
    rf_audio(0);
}
static void fm_watch(void)
{
    uint32_t th = SQ_TH;
    if (!fmw_open)                                 /* 9.3: the bars follow the FM chip's own reading while a station
                                                      plays; before, the meter was drawn once, at the switch to FM */
        draw_meter(0);
    if (fmw_off)
        return;
    rssi = rf_read(0x67) & 0x1FFu;
    if (sq_fac) {                                  /* the chip's decision */
        uint32_t sg = sq_seen(rssi);
        fmw_hi = sg ? fmw_hi + 1u : 0;
        fmw_lo = sg ? 0 : fmw_lo + 1u;
    } else {
        fmw_hi = rssi >= th ? fmw_hi + 1u : 0;
        fmw_lo = rssi + 8u < th ? fmw_lo + 1u : 0;
    }
    if (!fmw_open) {
        if (fmw_hi >= 3u) {                        /* somebody talks: music muted, their voice on */
            fmw_open = 1;
            fmw_hold = 100;
            R32(GPIOA + BSRR) = FM_SEL;
            squelch(1);
            bl_wake();
            fm_write(0x02, fm_reg2(1));
            draw_name();
            draw_status();
            draw_meter(1);
            draw_info();
        }
        return;
    }
    if (!fmw_lo)
        fmw_hold = 100;                            /* still there: about 2.5 s more after it ends */
    else if (!--fmw_hold) {                        /* gone: back to the music */
        fmw_open = 0;
        squelch(0);
        R32(GPIOA + BRR) = FM_SEL;
        fm_retune();                               /* the station again (in case the switch upset it); RDS stays */
        if (!bl_dark) {
            draw_name();
            draw_status();
            draw_meter(1);
            draw_info();
        }
        return;
    }
    draw_meter(0);
}

static void key_beep(void)                         /* 9.0: Settings > Beep: the home screen, Settings and the menus only */
{
    if ((beep_m & 1u) && !is_open && mode != M_FM
        && (in_menu <= SCR_MENU || in_menu == SCR_APPS || in_menu == SCR_CHM || in_menu == SCR_OFFS || in_menu == SCR_BRI))
        beep_out();
}

static uint8_t car_tone;                           /* 9.0c: a carrier is there and its tone or code not yet decided */
static void __attribute__((noinline)) listen(void)   /* 9.1: not inlined into the main loop: 56 bytes smaller */
{
    uint32_t th = SQ_TH, want, car;
    if (w4_phase && v4_ctx()) {                     /* 4VFO watch: a short look at the next slot */
        uint32_t r = rf_read(0x67) & 0x1FFu;
        rssi = r;
        w4_hit = sq_seen(r) ? w4_hit + 1u : 0u;
        if (w4_hit >= 2u) {
            uint32_t slot = w4_next, old = v4_active;
            v4_promote(slot);
            ps_kick();
            if (home4() && !bl_dark) {
                draw_home4_tile(old);
                draw_home4_tile(v4_active);
            }
        } else if (++w4_cnt >= (sq_fac ? 6u : 4u)) {
            w4_phase = 0;
            rf_hop(rxf());
            if (t_armed)
                t_rx_restart();
            if (sq_fac)
                sq_set(rxf());
            hi = lo = 0;
            if (home4() && !bl_dark && !ps_watch_look) {
                draw_home4_tile(w4_next);
                draw_home4_tile(v4_active);
            }
        } else if (home4() && !bl_dark && !ps_watch_look && (w4_cnt & 3u) == 0u)
            draw_home4_bar(w4_next);
        return;
    }
    if (dw_phase) {                                /* dual watch: a short look at the other side */
        uint32_t r = rf_read(0x67) & 0x1FFu;
        dw_hit = sq_seen(r) ? dw_hit + 1 : 0;
        if (dw_hit >= 2u) {                        /* a signal there: that side becomes the one in use */
            ab_switch();                           /* set_mode() keeps the listener on the new side (or stops it for FM/DCS) */
            ps_kick();                             /* stay awake on the new side */
            dw_hold = 150;
        } else if (++dw_cnt >= (sq_fac ? 6u : 4u)) {       /* the chip's decision takes a little longer to come */
            dw_phase = 0;
            rf_hop(rxf());
            if (t_armed)
                t_rx_restart();                    /* back on the main side: the modem FIFO starts clean, DTMF flag cleared */
            if (sq_fac)
                sq_set(rxf());
            hi = lo = 0;
        }
        return;
    }
    uint32_t rd = rx_dcs(), need = (rx_tone() || rd) && !mon, found, opn = 2;
    uint32_t f0c = need || sq_fac ? rf_read(0x0C) : 0u;   /* Classic plain channel: 0x0C is not used */
    /* 9.0c: as the factory reads 0x0C (found: 0x0800F78C, tail: 0x0800F188; Baofeng's DM-32 and the UV-K5 driver
       agree): a tone is found on bit 10, a code on bit 14, an inverted code on bit 15. The other station's tail is
       bit 11 (55 Hz) on a tone channel and bit 10 (the 134.4 Hz turn-off code) on a code channel: 8.5c-9.0a took
       bit 10 for "code found" as well, 9.0b took it alone, so any code opened and the right one was never asked for. */
    uint32_t fmask = rd ? (dcs_pol(CH_RINV) ? 0x8000u : 0x4000u) : 0x0400u, tmask = rd ? 0x0400u : 0x0800u;
    if (sq_fac) {                                  /* Factory: the chip's decision, nothing else */
        uint32_t sg = (f0c >> 1) & 1u;
        found = !need || (f0c & fmask);
        rssi = rf_read(0x67) & 0x1FFu;
        car = sg || rssi >= sq_look(rxf());
        hi = sg && found ? hi + 1 : 0;
        lo = sg ? 0 : lo + 1;
        opn = scanning ? 2u : 3u;
    } else {                                       /* Classic: the reading against 78 + 12 x level, as up to 7.2 */
        found = !need || (f0c & fmask);
        rssi = rf_read(0x67) & 0x1FFu;
        car = rssi >= th;
        hi = rssi >= th && found ? hi + 1 : 0;
        lo = rssi + 8u < th ? lo + 1 : 0;
    }
    tone_lost = found ? 0 : tone_lost + (need && (f0c & tmask) ? 5u : 1u);   /* 9.0c: the other station's tail counts
                                                      five looks: a tone channel shuts at once, a code channel at the second */
    car_tone = (uint8_t)(need && car);
    want = is_open;
    if (mon || (sql == 0 && !need))
        want = 1;
    else if (need && is_open && tone_lost >= (rd ? (scan_fast ? 20u : 10u) : (scan_fast ? 4u : 2u)))   /* carrier still there but the tone has gone (8.5c: 2
                                                      looks). 9.0c: a code may drop out for a word (171 ms): 10 looks,
                                                      as the factory's 200 ms; its turn-off code shuts at once */
        want = 0;
    else if (hi >= opn)
        want = 1;
    else if (is_open && lo >= (scan_fast ? 6u : 3u) && hl_pk >= rssi + 50u)   /* 8.5: a strong carrier that drops 25 dB at once has
                                                              ended: shut now, not after the hang, so the noise
                                                              burst (squelch tail) is not heard */
        want = 0;
    else if (lo >= (scanning ? (scan_fast ? 12u : 6u) : 15u) || (scanning && !is_open))   /* 8.3: about 0.3 s of hang, so a fluttering signal stays open */
        want = hi >= opn;
    if (text_hush) {
        text_hush--;
        want = 0;
    }
    if (is_open && rssi > hl_pk)
        hl_pk = (uint16_t)rssi;
    if (want != is_open) {
        hl_heard(want);
        if (want)
            hl_pk = (uint16_t)rssi;                /* the peak starts again with each signal (shared by the tail cut and the Heard log) */
        if (want && sql && !mon) {                 /* remember where and when something was heard */
            if (act[0].f != freq || up_s - act[0].t > 30u)
                for (uint32_t i = 7; i > 0; i--) {
                    act[i].f = act[i - 1].f;
                    act[i].t = act[i - 1].t;
                    act[i].level = act[i - 1].level;
                }
            act[0].f = freq;
            act[0].t = up_s;
            act[0].level = (uint16_t)rssi;
        }
        squelch(want);
        draw_rx();
    }
    /* 10.4scan: while hopping, the S meter repaints every 8th look (64 ms), not every hop; a
       held signal keeps it live. This keeps the hop look inside the 2 ms main-loop slot. */
    if (!scanning || scan_sig || scan_hold || !(scan_mtr++ & (scan_fast ? 15u : 7u)))
        draw_meter(0);
    if (is_open && !mon && !at_off && ++at_tick >= (scan_fast ? 16u : 8u)) {      /* auto tone: what the repeater sends */
        uint32_t r, v = rf_read(0x68), best = 0, bd = 11;
        at_tick = 0;
        if (!(v & 0x8000u)) {
            uint32_t t10 = udiv((v & 0x1FFFu) * 4843u, 10000, &r);
            for (uint32_t i = 0; i < 50u; i++) {
                uint32_t d = tone_regs[i][0] > t10 ? tone_regs[i][0] - t10 : t10 - tone_regs[i][0];
                if (d < bd) {
                    bd = d;
                    best = i + 1u;
                }
            }
        }
        if (!best && !rx_tone() && !rx_dcs()) {    /* no tone: perhaps a DCS code (bit 15 of 0x69 clear = found) */
            uint32_t hi = rf_read(0x69), code = 0;
            if (!(hi & 0x8000u)) {
                uint32_t lo = rf_read(0x6A) & 0xFFFu;
                for (uint32_t pass = 0; pass < 2u && !code; pass++, lo ^= 0xFFFu)
                    if ((lo >> 9) == 4u)
                        for (uint32_t i = 0; i < NDCS; i++)
                            if (dcs_codes[i] == (lo & 0x1FFu))
                                code = lo & 0x1FFu;
            }
            ad_hits = code && code == ad_last ? ad_hits + 1u : 0;
            ad_last = code;
            if (ad_hits == 3u && (ad_code != code || ad_f != freq)) {
                ad_code = code;
                ad_f = freq;
                draw_info();
            }
        }
        at_hits = best && best == at_last ? at_hits + 1u : 0;
        at_last = best;
        if (at_hits == 3u && (at_tone != best || at_f != freq)) {
            at_tone = best;
            at_f = freq;
            draw_info();
        }
    }
    if (dual && !v4_ctx() && !scanning && !mon && sql && other_freq() != rxf()
        && !(saver_lv && ps_idle >= PS_IDLE)) {    /* saver naps: ps_wake() alternates the sides itself */
                                                      /* 9.0d: not when the other
                                                      side is on this same frequency: with no tone or code of its own
                                                      it took over every signal this side's code had just kept out */
        if (is_open)
            dw_hold = 150;                         /* stay three seconds after a signal ends */
        else if (dw_hold)
            dw_hold--;
        else if (++dw_cnt >= (car_tone ? 50u : 15u)) {   /* every 300 ms of quiet (9.0c: a second for a carrier
                                                      whose tone or code is still being read) */
            dw_cnt = 0;
            dw_hit = 0;
            dw_phase = 1;
            rf_hop(other_freq());
            if (sq_fac)
                sq_set(other_freq());
        }
    }
    if (v4_watch && home4() && !mon && sql && !nentry
        && !(saver_lv && ps_idle >= PS_IDLE)) {    /* saver naps: ps_wake() alternates active and watched slots */
        if (is_open)
            w4_hold = 150;
        else if (w4_hold)
            w4_hold--;
        else if (++w4_cnt >= (car_tone ? 50u : 15u)) {
            uint32_t s;
            if (v4_next_target(&s)) {
                w4_cnt = w4_hit = 0;
                w4_next = s;
                w4_phase = 1;
                rf_hop(v4_f[s]);
                if (sq_fac)
                    sq_set(v4_f[s]);
                draw_home4_tile(v4_active);
                draw_home4_tile(s);
            } else
                w4_cnt = 0;
        }
    }
    if (!scanning) {
        scan_back = 0;
        scan_car = 0;
        scan_sig = 0;
        return;
    }
    {
        uint32_t hold = scan_holds(car), move_on = 0, delay = scan_delay * (scan_fast ? 250u : 125u);   /* 8 ms a look: 125 a second; Fast 4 ms: 250 */
        if (hold) {
            if (scan_resume == 2u) {               /* Time: stay for the Delay, then move on even if the signal goes on */
                if (!scan_sig) {
                    if (!delay)
                        move_on = 1;               /* Delay Off: look through signals, never hold */
                    else {
                        scan_sig = 1;
                        scan_hold = delay;
                        draw_all();
                    }
                } else if (!--scan_hold)
                    move_on = 1;
            } else {
                if (!scan_sig) {                   /* 9.1: the first look of a new signal: draw the whole readout for
                                                      the channel it stopped on (nothing else paints it) */
                    scan_sig = 1;
                    draw_all();
                }
                scan_hold = delay;                 /* stay while it is there; Delay counts after it drops */
            }
        } else if (scan_hold) {
            if (!--scan_hold)                      /* the delay is over: SCANNING comes back and the scan goes on */
                move_on = 1;
        } else if (scan_sig) {
            move_on = 1;                           /* Delay Off: the signal has gone */
        } else if (scan_wait)
            scan_wait--;
        else if (car && !scan_car) {               /* 9.0: something is here: give the squelch, and a CTCSS or DCS tone
                                                      (found after up to 0.4 s), time to decide before moving on */
            scan_car = 1;                          /* 9.1: no paint here: a carrier is not a signal until the squelch
                                                      and any tone or code agree, and the screen then says SCANNING */
            scan_wait = need ? (scan_fast ? 120u : 60u) : (scan_fast ? 6u : 3u);   /* 9.1: about 0.5 s for a tone or code, 24 ms without, at either speed */
        } else
            move_on = 1;
        if (move_on) {
            uint32_t was = scan_car || scan_sig;
            scan_car = 0;
            scan_sig = 0;
            scan_hold = 0;
            if (was)                               /* 9.1: the signal has gone: back to the word, not to a channel the
                                                      scan has already left */
                draw_name();
            if (scan_back) {                       /* back from the look at the priority channel */
                ch = scan_back - 1u;
                scan_back = 0;
                bump(1);
            } else if (prio && mode == M_CH && prio <= NCHAN && ch != prio - 1u && (++scan_n & 15u) == 0
                       && (sc_ok[(prio - 1u) >> 3] & (1u << ((prio - 1u) & 7u)))) {   /* skip/lockout hides prio too */
                scan_back = ch + 1u;
                ch = prio - 1u;
            } else
                bump(1);
            scan_tune();                           /* 9.1: frequency only when nothing else changed */
            scan_wait = sq_fac ? (scan_fast ? 6u : 3u) : (scan_fast ? 2u : 1u);   /* 9.1: the chip's own squelch needs a little longer to decide. 10.4scan: the same settle time in Fast (6 looks of 4 ms, 2 with Classic): the half-time Fast visit (3 looks) missed signals on air */
        }
    }
}


/* ---- boot logo and jingle ("WAVEX") -----------------------------------------------------------------
   An antenna sending three waves (green, blue, cyan) in step with a rising C-major arpeggio. The sound
   goes out on timer 1 / PA11, 8000 samples a second. */
#include "logo.h"
static void half_disc(uint32_t cx, uint32_t cy, uint32_t r, uint32_t color, uint32_t full)
{
    for (uint32_t dy = 0; dy <= r; dy++) {
        uint32_t dx = isqrt(r * r - dy * dy);
        lcd_rect(cx - dx, cy - dy, 2u * dx + 1u, 1, color);
        if (full && dy)
            lcd_rect(cx - dx, cy + dy, 2u * dx + 1u, 1, color);
    }
}

static void boot_wave(uint32_t r, uint32_t color)  /* a ring: a coloured half disc with the inside cleared */
{
    half_disc(120, 126, r, color, 0);
    half_disc(120, 126, r - 6u, C_BG, 0);
    half_disc(120, 126, 8, C_YEL, 1);
}

static void spk_out(int32_t s)                     /* one sample's pulse width; gives up if the timer never ticks */
{
    uint32_t n = 0;
    if (tts_dead)
        return;
    while (!(R32(TIM1_BASE + 0x10) & 1u))
        if (++n > 20000u) {
            tts_dead = 1;
            return;
        }
    R32(TIM1_BASE + 0x10) = 0;
    R32(TIM1_BASE + 0x40) = (uint32_t)(1000 + s * 7);
}

static void boot_note(uint32_t hz, uint32_t ms)
{
    uint32_t phase = 0, step = hz * 2097u, n = ms * 8u;     /* 2^24 / 8000 = 2097: phase in 1/2^24 turns */
    for (uint32_t i = 0; i < n && !tts_dead; i++) {
        int32_t env = i < 220u ? (int32_t)i : n - i < 400u ? (int32_t)(((n - i) * 36044u) >> 16) : 220;
        int32_t v = hz ? (tts_sin[(phase >> 16) & 255u] * env) >> 8 : 0;
        phase += step;
        spk_out(v);
    }
}

static void boot_show(void)
{
    uint32_t y0 = 268;
    lcd_clear();
    if (stu_fl & 2u) {                             /* 8.5: Studio's picture, a row at a time from the memory chip */
        uint8_t *b = (uint8_t *)0x20003400u;
        uint32_t woke = xf_wake();
        bl_on();
        for (uint32_t y = 0; y < HEIGHT; y++) {
            xf_read(PIC_BASE + y * 480u, b, 480);
            lcd_window(0, y, WIDTH, 1);
            for (uint32_t i = 0; i < 480u; i++)
                wr_byte(b[i]);
            R32(GPIOC + BSRR) = LCD_CS;
        }
        if (woke)
            hw_release();
        y0 = 276;
    } else {
    half_disc(120, 126, 8, C_YEL, 1);                                /* the antenna */
    lcd_rect(117, 134, 6, 43, C_CYAN);
    lcd_rect(105, 177, 30, 5, C_CYAN);
    lcd_rect(96, 187, 48, 3, C_BLUE);
    for (uint32_t y = 0; y < 52; y++) {                                /* the name */
        uint32_t start = 0, on = 0;
        for (uint32_t x = 0; x <= 140; x++) {
            uint32_t bit = x < 140u && ((logo_word[y][x >> 3] >> (7u - (x & 7u))) & 1u);
            if (bit && !on) { start = x; on = 1; }
            if (!bit && on) { lcd_rect(50 + start, 205 + y, x - start, 1, C_TEXT); on = 0; }
        }
    }
    if (!(stu_fl & 4u))
        text(&F_MED, 60, 268, "UV-32 RADIO", C_DIM, C_BG);
    lcd_rect(82, 312, 76, 3, C_CYAN);
    if (stu_fl & 4u)                               /* 9.0: the version at a glance (Parsons): under the name, or in the
                                                      corner when a call sign takes that place; not over a Studio picture */
        text(&F_S8, 164, 4, "WaveX " FW_VER FW_TAG, C_DIM, C_BG);
    else
        text_c(&F_S8, 292, "WaveX " FW_VER FW_TAG, C_DIM, C_BG);
    }
    if (stu_fl & 4u) {                             /* the call sign, and under it Studio's second line */
        char *t = xr(STU_BASE + 0x34u, 36, 0);
        uint32_t two;
        t[36] = t[11] = 0;
        two = t[12] != 0;
        if (y0 == 276u) {                          /* 8.5: over a picture: one even band along the bottom edge,
                                                      not a box around each line */
            uint32_t top = two ? 320u - 22u - 17u - 3u : 320u - 22u - 3u;
            lcd_rect(0, top, 240, 320u - top, C_BG);
            y0 = top + 2u;
        }
        text_c(&F_MED, y0, t, C_TEXT, C_BG);
        if (two)
            text_c(&F_SML, y0 + 22u, t + 12, C_DIM, C_BG);
    }
    bl_on();
}

/* After the radio chip is set up (the speaker path only works then): jingle and waves. */
static void boot_play(void)
{
    static const uint16_t notes[7][2] = { { 523, 160 }, { 0, 40 }, { 659, 170 }, { 0, 40 }, { 784, 190 }, { 0, 40 }, { 1047, 480 } };
    rf_write(0x30, 0x0000);
    /* sound: timer 1 set-up */
    for (uint32_t tries = 0; tries < 2; tries++) {   /* start the timer; again if it did not run */
        spk_begin(1999u, 1000u);
        tts_dead = 0;
        boot_note(0, 30);
        if (!tts_dead)
            break;
        delay_ms(50);
    }
    if (stu_nj || (stu_fl & 2u))                   /* 8.5: an own jingle or picture: no waves over it */
        stu_play(notes[0], 7, 0x58, stu_nj);
    else
    for (uint32_t i = 0; i < 7; i++) {
        boot_note(notes[i][0], notes[i][1]);
        if (i == 1) boot_wave(34, C_GREEN);                          /* the waves go out with the notes */
        if (i == 3) boot_wave(52, C_BLUE);
        if (i == 5) boot_wave(70, C_CYAN);
        if (i == 5) { boot_wave(52, C_BLUE); boot_wave(34, C_GREEN); }
    }
    R32(GPIOC + BRR) = SPK;
    R32(TIM1_BASE + 0x00) = 0;
    R32(TIM1_BASE + 0x44) = 0;
    R32(GPIOA + 0x00) = R32(GPIOA + 0x00) & ~(3u << 22);
    delay_ms(300);
    rf_tune();
}

static uint32_t top_bar_batt(void)                 /* screens that show the status bar */
{
    return in_menu == SCR_HOME || in_menu == SCR_MENU || in_menu == SCR_OFFS || in_menu == SCR_APPS ||
           in_menu == SCR_CLK || in_menu == SCR_FC || in_menu == SCR_LOG || in_menu == SCR_CW ||
           in_menu == SCR_REG || in_menu == SCR_CHK || in_menu == SCR_TOOLS;
}

void main_c(void)
{
    uint32_t last = K_NONE, stable = 0, tick = 0, r30, hold_key = K_NONE;   /* K_NONE: no key is being timed (Back is key 0) */

    SYST_CSR = 0;
    SYST_RVR = 96000u - 1u;
    SYST_CVR = 0;
    SYST_CSR = 5;
    pins_init();
    ck_init();
    make_input_pullup(GPIOC, 8);
    make_input_pullup(GPIOC, 9);
    R32(GPIOA + BSRR) = FM_SEL;
    make_output(GPIOA, 13);
    R32(GPIOF + BSRR) = FM_SDA | FM_SCL;
    make_output(GPIOF, 4);
    make_output(GPIOF, 5);
    R32(0x20001000u) = (uint32_t)idle_isr;        /* tick wakes ps_doze; its handler does nothing */
    R32(0x20001004u) = (uint32_t)u1_cable_isr;   /* the cable port: bytes wake the CPU into a small ring */
    cable_brr = R32(0x4001380Cu);                  /* the loader's cable speed (115200); the GPS speed comes from it */
    if (cable_brr < 100u || cable_brr > 5000u)
        cable_brr = 833u;
    U_ICR = 0x0Fu;
    R32(0x40013800u) |= 0x20u;                   /* receive interrupt */
    NVIC_ICPR = 1u << 27;
    NVIC_ISER = 1u << 27;
    __asm__ volatile("cpsie i");                  /* the cable port runs by interrupt from here on */
#ifdef WX_PAGER_PREVIEW
    say("uv32 fw " FW_VER FW_TAG " POCSAG preview");
#else
    say("uv32 fw " FW_VER FW_TAG);
#endif
    lcd_init();
    lcd_clear();
    sql = 3;
    step_i = 2;
    scan_delay = 3;                                /* 10.4scan: Settings > Delay starts at 3 s, Resume Normal, Speed Normal */
    scan_fast = 0;
    fm = 949;
    mode = M_CH;
    chx_init();                                   /* 8.4: a channel list in the memory chip, if one was loaded */
    for (ch = 0; ch + 1 < NCHAN && CH(ch).f != 16255000u; ch++)     /* start on the weather channel if the list has it */
        ;
    if (CH(ch).f != 16255000u)                      /* 8.5: or on the first channel */
        ch = 0;
    freq = CH(ch).f;
    other.mode = M_VFO;                           /* side B starts as a VFO on 146.520 */
    other.freq = 14652000u;
    tz12 = 12;                                    /* UTC until set otherwise (Settings > Zone) */
    saver_lv = 2;                                  /* battery saver: Normal unless Settings says otherwise */
    fmw_off = 1u;                                 /* 8.5: FM watch Off unless saved On */
    meter_offset_db = S_METER_OFFSET_DEF;          /* 9.6: 42 dB until Settings > S-meter says otherwise */
    set_load();                                   /* then whatever was saved last time */
    v4_load();
    if (disp_mode == DISP_4VFO) {
        w4_next = v4_active;
        freq = v4_f[v4_active] ? v4_f[v4_active] : 14652000u;
    }
    if (mode == M_CH) {
        if (ch_hide(ch))
            ch_step(1);
        if (disp_mode != DISP_4VFO) {
            freq = CH(ch).f;
            ch_mp = CH(ch).mp;                      /* apply the memory's modulation and power before the first tune */
        }
    }
    pal_load();
    lcd_clear();
    boot_show();                                  /* stays up until the home screen is drawn */
    if (mode == M_VFO || v4_ctx())
        rp_match();
    batt_init();
    batt_read();
    {                                              /* 8.4c: Settings > Chip, from the offsets page */
        volatile const uint16_t *pg = (volatile const uint16_t *)OF_PAGE;
        if (pg[511] == OF_MAGIC && pg[CHIP_WORD] == 1u)
            chip_set = 1;
        if (pg[511] == OF_MAGIC && pg[BEEP_WORD] >= 1u && pg[BEEP_WORD] <= 4u)
            beep_m = (uint8_t)((pg[BEEP_WORD] - 1u) & 1u);
        if (pg[511] == OF_MAGIC && pg[DCSI_WORD] == 2u)
            dcs_inv = 1;
        if (pg[511] == OF_MAGIC && (pg[SND_WORD] == 1u || pg[SND_WORD] == 2u))
            snd_pref = (uint8_t)pg[SND_WORD];
        if (pg[511] == OF_MAGIC && pg[LOCK_WORD] == 1u)
            klock = 1;
        if (pg[511] == OF_MAGIC && pg[BANK_WORD] != 0xFFFFu)
            bank_sel = pg[BANK_WORD] & BANK_MASK;
        if (pg[511] != OF_MAGIC || pg[SQT_WORD] != 1u) {   /* 9.0: once per radio: the Factory squelch (Settings > Sq), as a
                                                      new radio starts; 8.5 to 8.5f came up on Classic, where plain noise
                                                      reads S7 and can hold the squelch open at level 3 */
            sq_fac = 1;
            if (sql > 2u)
                sql = 2;
            of_put(SQT_WORD, 1u);
        }
        if (pg[511] == OF_MAGIC && pg[BRI_WORD] >= 5u && pg[BRI_WORD] <= 100u)
            bri = (uint8_t)pg[BRI_WORD];
        if (pg[511] == OF_MAGIC && pg[SMTR_WORD] >= 1u && pg[SMTR_WORD] <= 61u)
            meter_offset_db = (uint8_t)(pg[SMTR_WORD] - 1u);
        if (pg[511] == OF_MAGIC && pg[POS_WORD] != 0xFFFFu) {   /* 8.5e: My position (GPS app, P2) */
            pos_lat = (int32_t)(((uint32_t)pg[POS_WORD] << 16) | pg[POS_WORD + 1u]) - 54000000;
            pos_lon = (int32_t)(((uint32_t)pg[POS_WORD + 2u] << 16) | pg[POS_WORD + 3u]) - 108000000;
            pos_man = 1;
        }
        bl_on();
    }
    rf_start();
    rf_tune();
    r30 = rf_read(0x30);
    boot_play();
    /* The memory chip is left alone: no voice from it, no backup, no loading. */
    puts_("#chip r30=");
    put_hex(r30, 4);
    eol();
    if (gps_keep)
        gps_start();
    bt_pins(0);                                    /* Bluetooth wires idle the factory way before the module wakes */
    bt_power();
    home_draw();
    knob = (R16(GPIOC + IDR) >> 8) & 3u;

    for (;;) {
        uint32_t k;
        ps_doze();                                 /* the CPU sleeps for the 2 ms pass; interrupts wake it */
        poll();                                    /* cable bytes wake it into the ring */
        tick++;
        if (bl_redraw && !bl_dark) {               /* the light returned: paint the screen once again */
            bl_redraw = 0;
            if (in_menu == SCR_HOME)
                draw_all();
            else if (in_menu == SCR_CLK)
                ck_draw();
#if WX_PAGER
            else if (in_menu == SCR_PAGER)
                pager_draw();
#endif
        }
#if WX_PAGER
        if (pager_active) {
            pager_poll(tick);
            continue;  /* Pager owns the receiver until Back restores the normal radio. */
        }
#endif
        ck_poll();
        mlp_step();
        dmr_step();
        if (!bl_dark && (tick & 63u) == 0 && in_menu == SCR_CLK)
            ck_draw();

        knob_poll();
        if (cp_due && (int32_t)(ck_t - cp_due) >= 0) {   /* 8.5: a copied radio: its tone has had time to show */
            cp_due = 0;
            if (in_menu == SCR_HOME && mode == M_VFO)
                cm_name();
        }
        if (lk_ff >= 24u) {                        /* 8.5: wavexradio.com is knocking on the cable */
            lk_ff = 0;
            if (in_menu == SCR_HOME && !bt_link) {
                lk_run(2);
                home_draw();
            }
        }
        tick_seed += 1u + (R16(GPIOC + IDR) & 1u);
        if (knob_turned && (bl_dark || bl_dim)) { /* the knob wakes the light; in the dark it does nothing else */
            uint32_t dark = bl_dark;
            bl_wake();
            if (dark) {
                knob_turned = 0;
                ps_kick();                         /* turning the knob ends a nap even when only the light wakes */
                watch_cancel_look();
            }
        }
        if (knob_turned && klock) {              /* keys locked: the knob too */
            knob_turned = 0;
            if (in_menu == SCR_HOME)
                note("Locked: hold *");
        }
        if (knob_turned) {
            int32_t n = knob_turned;
            ps_kick();
            watch_cancel_look();
            bl_idle = 0;
            knob_turned = 0;
            if (in_menu == SCR_GPS || in_menu == SCR_RANGE || (in_menu == SCR_SAT && st_track))
                ;
            else if (in_menu == SCR_APPS)
                on_key(n > 0 ? K_KNOB_R : K_KNOB_L);
            else if (in_menu > SCR_MENU)
                on_key(n > 0 ? K_UP : K_DOWN);
            else if (in_menu) {
                if (bt_sub) {
                    for (int32_t k = n; k; k += k > 0 ? -1 : 1)
                        on_key(k > 0 ? K_UP : K_DOWN);
                } else {
                    for (; n > 0; n--)
                        menu_move(1);
                    for (; n < 0; n++)
                        menu_move(0);
                }
            } else {
                uint32_t was_scan = scanning;
                scanning = 0;
                if (was_scan && disp_mode == DISP_4VFO && mode == M_CH)
                    v4_enter();                    /* back to the active 4VFO slot after a channel scan */
                uint32_t kb = knob_banks && mode == M_CH && !v4_ctx();
                if (was_scan && home4())
                    home_draw();
                if (kb) {
                    char b[BANK_TXT];
                    for (int32_t k = n; k; k += k > 0 ? -1 : 1)
                        bank_cycle_step(k > 0);
                    bank_save();
                    draw_banks();
                    if (mode == M_CH && ch_hide(ch))
                        move(1);
                    else
                        draw_status();
                    bank_note(b);
                    note(b);
                } else if (mode == M_FM) {
                    entry = nentry = 0;            /* a half-typed frequency is dropped */
                    if (fms_dir)                   /* the knob stops a seek or scan first */
                        fms_stop();
                    if (fmx_n) {                   /* 10.4scan: saved FM stations, one a click */
                        for (; n > 0; n--)
                            fm_next(1);
                        for (; n < 0; n++)
                            fm_next(0);
                        scan_sig = 0;
                        retune();
                    } else {
                        for (; n > 1; n--)
                            bump(1);
                        for (; n < -1; n++)
                            bump(0);
                        move(n > 0);
                    }
                } else {
                    if (v4_ctx() && !v4_f[v4_active]) {
                        v4_f[v4_active] = 14652000u;
                        freq = 14652000u;
                        v4_quiet = 0;
                    }
                    for (; n > 1; n--)
                        bump(1);
                    for (; n < -1; n++)
                        bump(0);
                    move(n > 0);
                }
            }
        }

        if (in_menu == SCR_CHK && (tick & 511u) == 3u)   /* 8.3: the radio check, about once a second */
            chk_send();
        if ((tick & 7u) == 0) {                   /* keys every 16 ms */
            if (sq_note && !--sq_note)            /* the squelch message goes, the name comes back */
                draw_name();
            k = scan();
            k = scan();
            if (k != K_NONE) {
                if (bl_dark)
                    bl_swallow = 1;
                bl_wake();
                ps_kick();
                watch_cancel_look();
            } else {
                bl_swallow = 0;
                bl_time_tick(0);
            }
            if (bl_swallow)
                k = K_NONE;
            if (k == last) {
                if (stable < 255u) stable++;
            } else {
                if (hold_key != K_NONE && last == hold_key && !klock) {  /* let go early: the key's normal press */
                    key_beep();
                    on_key(hold_key);
                }
                hold_key = K_NONE;
                last = k;
                stable = 0;
            }
            /* Keys that do something else when held 0.7 s on the home screen: # the offset screen, * locks and
               unlocks the keys, Back turns reverse on and off. Their normal press then acts when they are let go. */
            if (stable == 2u && in_menu == SCR_HOME && !wx_alarm
                && (k == K_STAR || ((k == K_HASH || k == K_BACK || k == K_P1 || k == K_P2) && mode != M_FM && !nentry && !klock)
                    || ((k == K_SIDE1 || (k == K_SIDE0 && stu_key[2])) && !klock)))   /* 9.0e: the top side key held: the channel menu (or Studio's job for it); 8.5 to 9.0d the lower one */
                hold_key = k;
            else if (klock && !wx_alarm) {        /* locked: only holding * does anything */
                if (k != K_NONE && stable == 2u) {
                    const char *t = "Locked: hold *";
                    if (stu_fl) {                  /* 8.5: Studio's owner line, if there is one */
                        char *o = xr(STU_BASE + 0x40u, 16, 0);
                        o[15] = 0;
                        if (o[0])
                            t = o;
                    }
                    note(t);
                }
            } else if (k != K_NONE && k != K_MULTI && (stable == 2u || (stable >= 30u && (k == K_UP || k == K_DOWN) && !(stable & 3u)))) {
                if (stable == 2u)
                    key_beep();
                on_key(k);
            }
            if (hold_key != K_NONE && stable >= 45u) {
                uint32_t h = hold_key;
                hold_key = K_NONE;
                watch_cancel_look();
                if (h >= K_SIDE0)
                    side_act(stu_key[h - K_SIDE0 + 2u] ? stu_key[h - K_SIDE0 + 2u] : 0x85u);
                else
                    side_act(h == K_HASH ? 0x82u : h == K_STAR ? 0x80u : h == K_P1 ? 5u : h == K_P2 ? 0x83u : 0x81u);   /* 8.5: P1 held dual watch, P2 held monitor */
            }
        }

        if (gps_on) {
            gps_poll();
            if (gps_new && (tick & 127u) == 0) {
                if (in_menu == SCR_GPS)
                    gps_draw();
                else if (in_menu == SCR_RPT) {     /* at the first fix, then every five seconds */
                    gps_new = 0;
                    if (g_fix != rp_fixed || up_s - rp_seen >= 5u) {
                        rp_seen = up_s;
                        rp_draw();
                    }
                }
                else if (in_menu == SCR_SAT) {     /* once a second while following, every five in the list */
                    uint32_t n = utc_now();
                    gps_new = 0;
                    if (n != st_seen && (st_track || n - st_seen >= 5u)) {
                        st_seen = n;
                        if (st_track)
                            st_follow();
                        else
                            st_list();
                    }
                }
                else if (in_menu == SCR_HOME) {
                    gps_new = 0;
                    draw_gps_home();
                }
            }
        }
        bt_tick();
        if (in_menu == SCR_SPEC || in_menu == SCR_RANGE) {
            if (in_menu == SCR_SPEC)
                spec_step();
            else
                rg_tick();
        } else if (in_menu == SCR_FC || in_menu == SCR_CC) {
            t_bg_stop();                           /* the chip's frequency counter owns the radio chip */
        } else if (mode != M_FM) {
            static uint32_t sub;
            if (ps_sleep) {                        /* battery saver: the radio chip naps */
                if (++sub >= 10u) {
                    sub = 0;
                    if (!--ps_sleep)
                        ps_wake();
                }
            } else {
            if (in_menu == SCR_HOME && !scanning && !wx_ph && !rx_dcs()) {   /* 9.0c: not beside a receive code */
                if (!t_armed)                      /* Caller ID and DTMF heard on home too: modem on the current frequency */
                    t_bg_arm();
                if (!dw_phase && !w4_phase)        /* watch: not while the chip looks at the other side */
                    t_poll();
            } else
                t_bg_stop();
            if (++sub >= (scanning ? (scan_fast ? 2u : 4u) : 10u)) {   /* 9.1: a scan looks every 8 ms (4 ms in Fast), not every 22 */
                sub = 0;
                if (ps_skip)
                    ps_skip = 0;
                else if (wx_ph) {              /* weather look: runs in the saver's wake windows */
                    wx_step();
                    ps_step();
                } else {
                    static uint8_t rf_chk;
                    if (++rf_chk >= 25u) {         /* 8.4c: about twice a second: does the chip still hold its set-up? */
                        rf_chk = 0;
                        if (rf_read(0x10) != (cp4819 ? 0x007Au : 0x0318u)) {   /* no: it was reset (power dip?): again */
                            t_bg_stop();               /* the modem set-up went with the chip's reset */
                            rf_start();
                            rf_tune();
                            note("Radio chip set up again");
                        }
                    }
                    listen();
                    if (in_menu == SCR_HOME)
                        vo_step();
                    wx_step();
                    ps_step();
                    if (in_menu == SCR_MOFF)
                        moff_update();
                }
            }
            }
        } else {                                   /* FM broadcast: keep an ear on the other side */
            static uint32_t fsub;
            if (fms_dir && !fmw_open)
                fms_step();
            if (++fsub >= 10u) {
                fsub = 0;
                fm_watch();
            }
            rds_step();
        }

        if ((tick & 2047u) == 0) {                /* battery about every four seconds */
            uint32_t was = batt_pct(), had = batt != 0;
            batt_read();
            if ((batt_pct() != was || (batt != 0) != had) && !bl_dark) {
                if (in_menu == SCR_HOME)
                    draw_status();
                else if (top_bar_batt())
                    batt_icon();
            }
        }
        if ((tick & 127u) == 0 && (in_menu == SCR_FC || (in_menu == SCR_CC && !cc_stop)))
            fc_update();
        if ((tick & 127u) == 0 && in_menu == SCR_DIAG)
            diag_update();
        if ((tick & 255u) == 0) {
            draw_meter_text();
            if (bt_link)                           /* the computer's live view: about twice a second */
                bt_status();
            if ((tick & 511u) == 0) {
                up_s++;
                if (theme == THEME_AU_LIGHT && in_menu == SCR_HOME && !bl_dark)
                    light_clock();
                if (in_menu != SCR_SPEC && in_menu != SCR_RANGE) {
                    set_tick();
                    v4_tick();
                }
                if (!bt_link) {
                puts_("#st m=");
                put('0' + mode);
                puts_(" f=");
                put_hex(mode == M_FM ? fm : freq, 8);
                puts_(" rssi=");
                put_hex(rssi, 3);
                puts_(" open=");
                put('0' + is_open);
                puts_(" sq=");
                put('0' + sql);
                puts_(" tx=" );
                put('0');
                puts_(" bat=");
                put_hex(batt, 2);
                if (gps_on) {
                    puts_(" gps=");
                    put_hex(gps_bytes, 6);
                    put('/');
                    put_hex(gps_lines, 4);
                    put('/');
                    put_hex(gps_bad, 4);
                    put(g_fix ? 'F' : '-');
                }
                eol();
                }
            }
        }
    }
}
