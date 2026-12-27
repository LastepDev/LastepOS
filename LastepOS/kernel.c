/* LastepOS - ядро: железо (VBE-фреймбуфер, PS/2 мышь и клавиатура, PIT, RTC)
 * и главный цикл. Вся «картинка» и приложения - в gui.c. */
#include "gui.h"

typedef unsigned int size_t;

/* ---------- порты ---------- */
static inline void outb(u16 port, u8 v)  { __asm__ volatile("outb %0, %1" :: "a"(v), "Nd"(port)); }
static inline void outw(u16 port, u16 v) { __asm__ volatile("outw %0, %1" :: "a"(v), "Nd"(port)); }
static inline u8   inb(u16 port)         { u8 v; __asm__ volatile("inb %1, %0" : "=a"(v) : "Nd"(port)); return v; }

/* ---------- libc-минимум (gcc может сам вставлять вызовы) ---------- */
void *memcpy(void *d, const void *s, size_t n) {
    u8 *dd = d; const u8 *ss = s;
    while (n--) *dd++ = *ss++;
    return d;
}
void *memset(void *d, int c, size_t n) {
    u8 *dd = d;
    while (n--) *dd++ = (u8)c;
    return d;
}

/* ---------- графика: фреймбуфер из VBE ---------- */
#define BACKBUF ((u32 *)0x400000)       /* 4 МБ: нужно не менее 16 МБ ОЗУ (обои 0x600000, tmp 0x800000) */
#define VBE_INFO 0x8000                 /* ModeInfoBlock, оставлен загрузчиком */

static u8 *lfb;
static u32 pitch, bpp;

static void gfx_init(void) {
    pitch = *(volatile u16 *)(VBE_INFO + 0x10);
    bpp   = *(volatile u8  *)(VBE_INFO + 0x19);
    lfb   = (u8 *)*(volatile u32 *)(VBE_INFO + 0x28);
}

static void flip(void) {
    const u32 *src = BACKBUF;
    for (int y = 0; y < SH; y++, src += SW) {
        u8 *dst = lfb + y * pitch;
        if (bpp == 32) {
            u32 n = SW; const u32 *s = src;
            __asm__ volatile("rep movsl" : "+D"(dst), "+S"(s), "+c"(n) :: "memory");
        } else if (bpp == 24) {
            for (int x = 0; x < SW; x++) { u32 c = src[x]; dst[3*x] = (u8)c; dst[3*x+1] = (u8)(c >> 8); dst[3*x+2] = (u8)(c >> 16); }
        } else if (bpp == 16) {
            u16 *d = (u16 *)dst;
            for (int x = 0; x < SW; x++) { u32 c = src[x]; d[x] = (u16)(((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F)); }
        }
    }
}

/* ---------- таймер (PIT, канал 0) ---------- */
static u16 pit_last; static u32 pit_acc, ms_total;
static void pit_init(void) {
    outb(0x43, 0x34); outb(0x40, 0); outb(0x40, 0);   /* режим 2, счёт 65536 */
    outb(0x43, 0x00); u8 lo = inb(0x40); u8 hi = inb(0x40);
    pit_last = (u16)(lo | (hi << 8));
}
static u32 millis(void) {
    outb(0x43, 0x00);
    u8 lo = inb(0x40); u8 hi = inb(0x40);
    u16 now = (u16)(lo | (hi << 8));
    pit_acc += (u16)(pit_last - now);
    pit_last = now;
    ms_total += pit_acc / 1193;
    pit_acc %= 1193;
    return ms_total;
}

/* ---------- часы (CMOS RTC) ---------- */
static u8 cmos_read(u8 reg) { outb(0x70, reg); return inb(0x71); }
static int bcd(int v) { return cmos_read(0x0B) & 4 ? v : (v & 0x0F) + (v >> 4) * 10; }

void plat_time(int *h, int *m, int *s) {
    int tries = 100000;
    while ((cmos_read(0x0A) & 0x80) && --tries) { }
    *s = bcd(cmos_read(0x00)); *m = bcd(cmos_read(0x02)); *h = bcd(cmos_read(0x04));
}
void plat_date(int *d, int *mo, int *y) {
    *d = bcd(cmos_read(0x07)); *mo = bcd(cmos_read(0x08)); *y = 2000 + bcd(cmos_read(0x09));
}

void plat_cpu(char *out) {
    u32 a, b, c, d;
    __asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(0));
    for (int i = 0; i < 4; i++) { out[i] = (char)(b >> (8 * i)); out[4 + i] = (char)(d >> (8 * i)); out[8 + i] = (char)(c >> (8 * i)); }
    out[12] = 0;
}
int plat_ram_mb(void) {                 /* BIOS int 15h/E801, сохранено загрузчиком */
    u32 lo = *(volatile u16 *)0x8200, hi = *(volatile u16 *)0x8202;
    if (!lo && !hi) return 0;
    return (int)((1024 + lo + hi * 64) / 1024);
}

/* ---------- контроллер PS/2: мышь и клавиатура ---------- */
static int kbc_wait_write(void) { for (int i = 0; i < 100000; i++) if (!(inb(0x64) & 2)) return 1; return 0; }
static int kbc_wait_read(void)  { for (int i = 0; i < 100000; i++) if (inb(0x64) & 1) return 1; return 0; }

static void mouse_cmd(u8 b) {
    kbc_wait_write(); outb(0x64, 0xD4);
    kbc_wait_write(); outb(0x60, b);
    if (kbc_wait_read()) (void)inb(0x60);           /* ACK */
}
static void mouse_init(void) {
    while (inb(0x64) & 1) (void)inb(0x60);
    kbc_wait_write(); outb(0x64, 0xA8);              /* включить порт мыши */
    kbc_wait_write(); outb(0x64, 0x20);
    u8 cfg = kbc_wait_read() ? inb(0x60) : 0x47;
    cfg &= (u8)~0x20;                                /* тактирование мыши включено */
    kbc_wait_write(); outb(0x64, 0x60);
    kbc_wait_write(); outb(0x60, cfg);
    mouse_cmd(0xF6);                                 /* настройки по умолчанию */
    mouse_cmd(0xF4);                                 /* начать передачу данных */
}

static void mouse_byte(u8 b) {
    static u8 pkt[3]; static int n;
    if (n == 0 && !(b & 8)) return;                  /* рассинхронизация */
    pkt[n++] = b;
    if (n < 3) return;
    n = 0;
    int dx = pkt[1], dy = pkt[2];
    if (pkt[0] & 0x10) dx -= 256;
    if (pkt[0] & 0x20) dy -= 256;
    gui_mouse(dx, -dy, pkt[0] & 7);
}

static void kbd_byte(u8 b) {
    static int ext, skip;
    if (skip) { skip--; return; }
    if (b == 0xE0) { ext = 1; return; }
    if (b == 0xE1) { skip = 5; return; }             /* Pause/Break */
    gui_scancode(b & 0x7F, ext, b & 0x80);
    ext = 0;
}

/* ---------- питание ---------- */
static u8 inb_(u16 p) { return inb(p); }
static inline u16 inw(u16 port) { u16 v; __asm__ volatile("inw %1, %0" : "=a"(v) : "Nd"(port)); return v; }
/* ---- ATA PIO (LBA28): простой диск для сохранения файлов ---- */
static u16 ata_base; static int ata_drv = -1;
static int ata_wait(int want_drq) {
    for (int i = 0; i < 2000000; i++) {
        u8 s = inb(ata_base + 7);
        if (s & 1) return 0;
        if (!(s & 0x80) && (!want_drq || (s & 8))) return 1;
    }
    return 0;
}
static void ata_sel(int drv, u32 lba) { outb(ata_base + 6, (u8)(0xE0 | (drv << 4) | ((lba >> 24) & 15))); }
static void ata_detect(void) {
    static const u16 bases[2] = { 0x1F0, 0x170 };
    for (int b = 0; b < 2; b++) for (int d = 0; d < 2; d++) {
        ata_base = bases[b];
        outb(ata_base + 6, (u8)(0xA0 | (d << 4)));
        for (int i = 0; i < 4; i++) inb(ata_base + 7);
        u8 st = inb(ata_base + 7);
        if (st == 0 || st == 0xFF) continue;
        outb(ata_base + 7, 0xEC);
        for (int i = 0; i < 4; i++) inb(ata_base + 7);
        if (inb(ata_base + 7) == 0) continue;
        for (int i = 0; i < 2000000 && (inb(ata_base + 7) & 0x80); i++) ;
        if (inb(ata_base + 4) || inb(ata_base + 5)) continue;          /* ATAPI/SATA - не наш случай */
        if (!ata_wait(1)) continue;
        u16 id[256];
        for (int i = 0; i < 256; i++) id[i] = inw(ata_base);
        u32 total = id[60] | ((u32)id[61] << 16);
        if (total >= 300) { ata_drv = d; return; }
    }
    ata_drv = -1;
}
int plat_disk_ok(void) { return ata_drv >= 0; }
int plat_disk_read(u32 lba, void *buf, int n) {
    u16 *p = buf;
    while (n > 0) {
        int c = n > 128 ? 128 : n;
        ata_sel(ata_drv, lba); outb(ata_base + 2, (u8)c); outb(ata_base + 3, (u8)lba); outb(ata_base + 4, (u8)(lba >> 8)); outb(ata_base + 5, (u8)(lba >> 16));
        outb(ata_base + 7, 0x20);
        for (int s = 0; s < c; s++) { if (!ata_wait(1)) return 0; for (int i = 0; i < 256; i++) *p++ = inw(ata_base); }
        lba += (u32)c; n -= c;
    }
    return 1;
}
int plat_disk_write(u32 lba, const void *buf, int n) {
    const u16 *p = buf;
    while (n > 0) {
        int c = n > 128 ? 128 : n;
        ata_sel(ata_drv, lba); outb(ata_base + 2, (u8)c); outb(ata_base + 3, (u8)lba); outb(ata_base + 4, (u8)(lba >> 8)); outb(ata_base + 5, (u8)(lba >> 16));
        outb(ata_base + 7, 0x30);
        for (int s = 0; s < c; s++) { if (!ata_wait(1)) return 0; for (int i = 0; i < 256; i++) outw(ata_base, *p++); }
        outb(ata_base + 7, 0xE7);
        if (!ata_wait(0)) return 0;
        lba += (u32)c; n -= c;
    }
    return 1;
}
/* COM1 (16550): мост к настоящему ИИ на хосте */
static int ser_ready;
static void ser_init(void) { outb(0x3F9, 0); outb(0x3FB, 0x80); outb(0x3F8, 1); outb(0x3F9, 0); outb(0x3FB, 3); outb(0x3FA, 0xC7); outb(0x3FC, 3); ser_ready = 1; }
void plat_serial_put(u8 c) {
    if (!ser_ready) ser_init();
    for (int i = 0; i < 200000; i++) { u8 l = inb(0x3FD); if (l == 0xFF) return; if (l & 0x20) { outb(0x3F8, c); return; } }
}
int plat_serial_get(void) {
    if (!ser_ready) ser_init();
    u8 l = inb(0x3FD);
    return (l != 0xFF && (l & 1)) ? inb(0x3F8) : -1;
}
void plat_beep(int hz) {
    if (hz <= 0) { outb(0x61, inb(0x61) & 0xFC); return; }
    u32 d = 1193182u / (u32)hz;
    outb(0x43, 0xB6); outb(0x42, (u8)(d & 255)); outb(0x42, (u8)(d >> 8));
    outb(0x61, inb(0x61) | 3);
}
void *plat_exec_mem(void) { return (void *)0x200000; }

static void halt_forever(void) { for (;;) __asm__ volatile("cli; hlt"); }

static void reboot(void) {
    kbc_wait_write();
    outb(0x64, 0xFE);                                /* импульс сброса через 8042 */
    halt_forever();
}
static void poweroff(void) {
    outw(0x4004, 0x3400);                            /* VirtualBox */
    outw(0x604, 0x2000);                             /* QEMU */
    outw(0xB004, 0x2000);                            /* Bochs / старый QEMU */
    halt_forever();
}

/* ---------- главный цикл ---------- */
void kmain(void) {
    gfx_init();
    pit_init();
    mouse_init();
    ata_detect();
    gui_init(BACKBUF, (u32 *)0x600000, (u32 *)0x800000);
    gui_render();
    flip();
    for (;;) {
        while (inb(0x64) & 1) {
            u8 st = inb(0x64);
            u8 d = inb(0x60);
            if (st & 0x20) mouse_byte(d); else kbd_byte(d);
        }
        gui_tick(millis());
        if (gui_dirty()) { gui_render(); flip(); }
        int ex = gui_exit_request();
        if (ex) gui_flush();
        if (ex == 2) reboot();
        if (ex == 1) poweroff();
        __asm__ volatile("pause");
    }
}
