CAPRES = 0xe6e3d80; LB = 0xe6e3d90; TEXTVT = 0xa313e10; LOOKUP8 = 0x1e19c48; UPDATE = 0x1b03830; ONPROP = 0x51667a0; SETLIT = 0x23a1f50; LAYOUT = 0x23a2260; DIRTY = 0x1b02210; CHANGED = 0x23a2060;
ENTRY(cap)
SECTIONS {
  . = 0x8ec9400;
  .text : { *(.text.0cap) *(.text) *(.text.unlikely) }
  ASSERT(. <= 0x8ec9b00, "too big")
  .rest : { *(.rodata*) *(.data*) *(.bss*) }
  ASSERT(SIZEOF(.rest) == 0, "code pages cannot be read: no constants")
  /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) }
}
