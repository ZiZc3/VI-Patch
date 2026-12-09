PAD0   = 0xE063630;
GSTATE = 0xE7C6B00;
RADIO  = 0xDCEC6C0;
FCST   = 0xE7C7E00;
BACK   = 0x8412409;
CAMF   = 0xD826970;

GPDIR  = 0xADB8A30;
VT_TP  = 0xA2DF1D8;
VT_FP  = 0xA2DEF70;
ENTRY(gyro_entry)
SECTIONS {
  . = 0x8F6A600;
  .text : { stub.o(.text) *(.text) }
  ASSERT(. <= 0x8F6A940, "gyro XML text too big (caves.map: 0x8F6A940 = gyro XML text2)")
  /* right after .text, below Dismemberment (0x8F6AB60): kept out of ViceTuner v1.32 frame gen (0x8F6ABC0..), issue #178 */
  . = 0x8F6A940;
  .text2 : { *(.text2) }
  ASSERT(. <= 0x8F6AB60, "gyro XML text2 too big (caves.map: 0x8F6AB60 = Dismemberment)")
  /* game code pages are execute-only: every constant goes to free bss (written at install) */
  . = 0xE7C6C00;
  .rodata : { *(.rodata*) *(.data*) *(.bss*) *(COMMON) }
  ASSERT(SIZEOF(.rodata) == 0, "XML build: no constants in memory")
  /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) }
}
