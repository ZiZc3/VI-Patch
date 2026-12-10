#!/bin/sh
# Body Shape engine (breast rows) -> breast.bin (own block RVA 0xE804000, runtime 0xEC04000), and the text-chain cave -> chain.bin.
# The result is already pasted into ../patches.h (gBSE + the Body Shape lines of g_names); rerun gen.py / gen2.py only if you change
# breast.c, chain.asm or the row texts (they start from patches.h.orig = the 1.9.5 file).
set -e
gcc -Os -ffreestanding -fno-pic -fno-pie -mno-red-zone -fno-jump-tables -fno-asynchronous-unwind-tables -fno-stack-protector \
    -fcf-protection=none -fno-builtin -c breast.c -o breast.o
ld -T link.ld -o breast.elf breast.o
objcopy -O binary -j .text breast.elf breast.bin
nasm -f bin -o chain.bin chain.asm
ls -l breast.bin chain.bin
# host test of the engine logic against a mock of the game (needs an x86-64 Linux box):
#   gcc -O1 -no-pie -fno-stack-protector -w -Wl,-Ttext-segment=0x30000000 -o test_engine test_engine.c && ./test_engine
