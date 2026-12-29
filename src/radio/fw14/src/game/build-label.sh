#!/bin/bash
# the in-game label code -> ../label_cave.h
set -e; cd "$(dirname "$(readlink -f "$0")")"; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
gcc -Os -Wall -Wextra -ffreestanding -fpie -mno-red-zone -mgeneral-regs-only -fno-asynchronous-unwind-tables -fno-stack-protector -fcf-protection=none -fno-jump-tables -c label.c -o $T/c.o
gcc -c label.S -o $T/s.o; ld -T label.ld -o $T/g.elf $T/s.o $T/c.o; objcopy -O binary -j .text $T/g.elf $T/g.bin
C=0x$(nm $T/g.elf | awk '$3=="cap"{print $1}'); K=0x$(nm $T/g.elf | awk '$3=="tick"{print $1}'); [ $((C)) = $((0x8ec9400)) ]; [ $((K)) = $((0x8ec9450)) ]
rel() { python3 -I -c 'import sys; o,s,t=(int(x,16) for x in sys.argv[1:]); print(", ".join(hex(b) for b in bytes([o])+((t-s-5)&0xffffffff).to_bytes(4,"little")))' $1 $2 $3; }
{ echo '/* made by src/game/build-label.sh */'; echo '#define LABEL_AT 0x8ec9400u'; echo '#define LABEL_TICK 0x50u              /* where the part that runs every frame starts */'; echo '#define LB_AT 0xe6e3d90u             /* {text, times set, radio seen off, labels found, ...} up to 0xe6e3e00 */'; echo '#define TICK_SITE 0x8c177f0u          /* the word with the call at 0x8c177f3 */'
  echo "static const uint8_t CAP_JMP[5] = { $(rel e9 8ec9d80 $C) };           /* CAPC -> cap */"
  echo "static const uint8_t TICK_ORIG[8] = { 0xf7, 0x31, 0xd2, $(rel e8 8c177f3 1b03830) };"
  echo "static const uint8_t TICK_HOOK[8] = { 0xf7, 0x31, 0xd2, $(rel e8 8c177f3 $K) };"
  echo "static const uint8_t LABEL_CODE[] = {$(xxd -i < $T/g.bin | tr -d '\n ')};"; } > ../label_cave.h
objdump -d -Mintel $T/g.elf | cut -f1,3; ls -l $T/g.bin
