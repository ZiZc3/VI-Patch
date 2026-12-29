#!/bin/bash
# the in-game code -> ../picture_cave.h
set -e; cd "$(dirname "$(readlink -f "$0")")"; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
gcc -Os -Wall -Wextra -ffreestanding -fpie -mno-red-zone -mgeneral-regs-only -fno-asynchronous-unwind-tables -fno-stack-protector -fcf-protection=none -fno-jump-tables -c work.c -o $T/w.o
gcc -c hook.S -o $T/h.o; ld -T game.ld -o $T/g.elf $T/h.o $T/w.o; objcopy -O binary -j .text $T/g.elf $T/g.bin
{ echo '/* made by src/game/build.sh */'; echo '#define PIC_CODE_AT 0x8ec9e00u'
  echo "#define PIC_PICK 0x$(nm $T/g.elf | awk '$3=="pick"{print $1}' | sed 's/^0*//')u"
  P=0x$(nm $T/g.elf | awk '$3=="pick"{print $1}'); H=0x$(nm $T/g.elf | awk '$3=="hook"{print $1}'); [ $((H)) = $((0x8ec9e00)) ]
  jmp8() { python3 -I -c 'import sys; s,t=(int(x,16) for x in sys.argv[1:]); print(", ".join(hex(b) for b in b"\xe9"+((t-s-5)&0xffffffff).to_bytes(4,"little")+b"\x90"*3))' $1 $2; }
  echo "#define PICK_SITE 0x37154b0u"
  echo "#define PICK_J_BYTES { $(jmp8 0x37154b0 $P) }"
  echo "#define NAMES_HOOKJ_BYTES { $(jmp8 0x1e19c40 $H) }"
  echo "static const uint8_t PIC_CODE[] = {$(xxd -i < $T/g.bin | tr -d '\n ')};"; } > ../picture_cave.h
objdump -d -Mintel $T/g.elf | cut -f1,3; ls -l $T/g.bin
