; ============================================================
;  LastepOS - загрузчик (boot sector, 512 байт)
;  1. Читает ядро с дискеты в память по адресу 0x10000
;  2. Включает графический режим VBE 800x600 и A20 и переходит в 32-битный защищённый режим
;  3. Передаёт управление ядру
;  KERNEL_SECTORS передаётся из Makefile (-DKERNEL_SECTORS=N)
; ============================================================
[org 0x7C00]
[bits 16]

KERNEL_SEG   equ 0x1000          ; 0x1000:0000 = 0x10000
SECTORS_TRK  equ 18              ; геометрия 1.44 МБ дискеты
HEADS        equ 2

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    sti
    mov [boot_drive], dl

    mov si, msg_boot
    call print

    ; ---- загрузка ядра (по одному сектору, CHS) ----
    mov ax, KERNEL_SEG
    mov es, ax
    xor bx, bx
    mov ch, 0                    ; цилиндр
    mov dh, 0                    ; головка
    mov cl, 2                    ; сектор (нумерация с 1; 1 = загрузчик)
    mov di, KERNEL_SECTORS
.next:
    call read_one
    add bx, 512
    jnc .nowrap
    mov ax, es
    add ax, 0x1000
    mov es, ax
.nowrap:
    inc cl
    cmp cl, SECTORS_TRK + 1
    jb .same
    mov cl, 1
    inc dh
    cmp dh, HEADS
    jb .same
    mov dh, 0
    inc ch
.same:
    dec di
    jnz .next

    ; ---- объём памяти (int 15h/E801) -> 0x8200: КБ до 16 МБ, 0x8202: блоки по 64 КБ выше ----
    mov word [0x8200], 0
    mov word [0x8202], 0
    mov ax, 0xE801
    int 0x15
    jc .noram
    test ax, ax
    jnz .haveram
    mov ax, cx
    mov bx, dx
.haveram:
    mov [0x8200], ax
    mov [0x8202], bx
.noram:

    ; ---- графический режим VBE: пробуем 800x600 (24/32 бит), затем 800x600x16 ----
    xor ax, ax
    mov es, ax
    mov si, vbe_modes
.vbe_try:
    lodsw
    test ax, ax
    jz vbe_fail
    mov [cur_mode], ax
    mov [mode_ptr], si
    mov cx, ax
    mov di, 0x8000               ; сюда BIOS кладёт ModeInfoBlock (читает ядро)
    mov ax, 0x4F01
    int 0x10
    cmp ax, 0x004F
    jne .vbe_next
    mov bx, [cur_mode]
    or bh, 0x40                  ; линейный фреймбуфер
    mov ax, 0x4F02
    int 0x10
    cmp ax, 0x004F
    je .vbe_ok
.vbe_next:
    mov si, [mode_ptr]
    jmp .vbe_try
.vbe_ok:

    ; ---- в защищённый режим ----
    cli
    in al, 0x92                  ; быстрое включение A20
    or al, 2
    out 0x92, al
    lgdt [gdt_desc]
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    jmp 0x08:pm_entry

; ---- чтение одного сектора в ES:BX, повтор при ошибке ----
read_one:
    pusha
    mov si, 3
.retry:
    mov ah, 0x02
    mov al, 1
    mov dl, [boot_drive]
    int 0x13
    jnc .ok
    xor ah, ah                   ; сброс контроллера
    mov dl, [boot_drive]
    int 0x13
    dec si
    jnz .retry
    mov si, msg_err
    call print
    cli
    hlt
.ok:
    popa
    ret

print:                           ; печать строки DS:SI через BIOS
    lodsb
    test al, al
    jz .done
    mov ah, 0x0E
    int 0x10
    jmp print
.done:
    ret

vbe_fail:
    mov si, msg_vbe
    call print
    cli
    hlt
vbe_modes:  dw 0x115, 0x114, 0
cur_mode:   dw 0
mode_ptr:   dw 0
boot_drive: db 0
msg_boot:   db "LastepOS: loading kernel...", 13, 10, 0
msg_err:    db "Disk read error!", 0
msg_vbe:    db "VBE 800x600 not supported", 0

; ---- GDT: плоская модель 4 ГБ ----
align 8
gdt:
    dq 0                         ; нулевой дескриптор
    dq 0x00CF9A000000FFFF        ; 0x08: код ring0
    dq 0x00CF92000000FFFF        ; 0x10: данные ring0
gdt_end:
gdt_desc:
    dw gdt_end - gdt - 1
    dd gdt

[bits 32]
pm_entry:
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x9F000
    jmp 0x10000                  ; ядро

times 510 - ($ - $$) db 0
dw 0xAA55
