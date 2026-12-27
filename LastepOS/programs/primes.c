#include "lexe.h"
void _start(const Api *a) {
    a->puts("Простые числа до 200:\n");
    int n = 0;
    for (int i = 2; i <= 200; i++) {
        int ok = 1;
        for (int d = 2; d * d <= i; d++) if (i % d == 0) { ok = 0; break; }
        if (ok) { a->num(i); a->putc(' '); n++; }
    }
    a->puts("\nВсего: "); a->num(n); a->putc('\n');
}
