PD = 0xe6e3b00; NAMES = 0x8ec9d80; FACTORY = 0x8e418b0; GETTEX = 0x8e51250; PICK_BACK = 0x37154b8; PICK_NONE = 0x37154e0;
ENTRY(hook)
SECTIONS {
  . = 0x8ec9e00;
  .text : { *(.text.0hook) *(.text) *(.text.unlikely) . = ALIGN(16); *(.text.1pick) }
  ASSERT(. <= 0x8eca000, "too big")
  .rest : { *(.rodata*) *(.data*) *(.bss*) }
  ASSERT(SIZEOF(.rest) == 0, "code pages cannot be read: no constants")
  /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) }
}
