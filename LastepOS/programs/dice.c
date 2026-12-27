#include "lexe.h"
void _start(const Api *a) {
    a->puts("Бросок двух кубиков: ");
    int x = a->rand() % 6 + 1, y = a->rand() % 6 + 1;
    a->num(x); a->puts(" + "); a->num(y); a->puts(" = "); a->num(x + y);
    a->puts("\nВремя работы системы, мс: "); a->num((int)a->millis()); a->putc('\n');
}
