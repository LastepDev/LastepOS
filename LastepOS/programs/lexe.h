/* API для программ LastepOS (.exe). Программа линкуется по адресу 0x200000, вход - _start(api). */
typedef struct {
    void (*puts)(const char *utf8);
    void (*putc)(int ch);
    void (*num)(int v);
    unsigned (*millis)(void);
    int  (*rand)(void);
} Api;
