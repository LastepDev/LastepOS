OUTPUT_FORMAT(binary)
ENTRY(_start)
SECTIONS {
    . = 0x200004;
    .text : { *(.text._start) *(.text*) }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
}
