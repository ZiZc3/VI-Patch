ENTRY(entry)
SECTIONS { . = 0x0ec04000; .text : { *(.text.entry) *(.text*) } /DISCARD/ : { *(.data*) *(.bss*) *(.rodata*) *(.comment) *(.note*) *(.eh_frame*) } }
