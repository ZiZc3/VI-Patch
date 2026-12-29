#!/bin/bash
# Builds gta-radio.elf. Needs a PS5 payload SDK that knows your firmware (14.23 / 14.40 / 14.42: built from its master, not the v0.50 release).
set -e; cd "$(dirname "$(readlink -f "$0")")"; CC="${PS5_PAYLOAD_SDK:?set PS5_PAYLOAD_SDK}/bin/prospero-clang"; I="-I../player -I../third_party"; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
for f in main gm station picture; do "$CC" -O2 -Wall -Wextra -Werror $I -c src/$f.c -o $T/$f.o; done
"$CC" -O2 -Wall -Wno-unused-function -Wno-format-truncation $I -c src/player.c -o $T/player.o
"$CC" -O2 -w $I -c ../player/decoders.c -o $T/decoders.o
"$CC" -o gta-radio.elf $T/*.o
sha256sum gta-radio.elf
