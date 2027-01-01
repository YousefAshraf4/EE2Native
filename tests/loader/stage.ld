SECTIONS
{
    . = 0x00600000;
    .text : { *(.first) *(.text*) }
    .rodata : { *(.rodata*) *(.data*) *(.lit*) }
    .bss : { *(.bss*) }
    /DISCARD/ : { *(.reginfo) *(.MIPS.*) *(.comment) *(.gnu*) *(.pdr) *(.eh_frame*) }
}
