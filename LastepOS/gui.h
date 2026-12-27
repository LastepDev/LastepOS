/* Общий интерфейс графической оболочки LastepOS */
#ifndef GUI_H
#define GUI_H

typedef unsigned char  u8;
typedef unsigned short u16;
typedef unsigned int   u32;

#define SW 800
#define SH 600

/* --- интерфейс оболочки (gui.c) --- */
void gui_init(u32 *target, u32 *wall, u32 *tmp); /* target, wall, tmp: буферы SW*SH пикселей */
void gui_scancode(u8 sc, int ext, int up);  /* сырые коды клавиатуры (set 1) */
void gui_char(u16 cp);                      /* готовый символ (для тестов) */
void gui_mouse(int dx, int dy, int buttons);/* относительное движение, кнопки: 1=левая */
void gui_mouse_abs(int x, int y, int buttons);
void gui_tick(u32 ms);                      /* вызывать в цикле, ms - монотонные миллисекунды */
int  gui_dirty(void);                       /* нужна ли перерисовка */
void gui_render(void);                      /* рисует кадр в target */
int  gui_exit_request(void);                /* 0 - нет, 1 - выключение, 2 - перезагрузка */

/* --- то, что должна дать платформа (kernel.c) --- */
void plat_time(int *h, int *m, int *s);
void plat_date(int *d, int *mo, int *y);
void plat_cpu(char *out);        /* строка производителя CPU, до 13 байт */
int  plat_ram_mb(void);
int  plat_disk_ok(void);                       /* есть ли диск для сохранения */
int  plat_disk_read(u32 lba, void *buf, int n);
int  plat_disk_write(u32 lba, const void *buf, int n);
void *plat_exec_mem(void);                     /* адрес загрузки .exe (0 - запуск недоступен) */
void plat_serial_put(u8 c);                      /* COM1: мост к ИИ на хосте */
int  plat_serial_get(void);                      /* -1, если байтов нет */
void plat_beep(int hz);                        /* PC-динамик, 0 - выключить */
void gui_flush(void);                          /* записать файлы на диск */          /* объём ОЗУ в МБ, 0 - неизвестно */

#endif
