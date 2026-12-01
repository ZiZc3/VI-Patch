# viradio.elf: the Custom station as a live radio station (README.md here). Needs the PS5 payload SDK (PS5_PAYLOAD_SDK).
include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk

all: viradio.elf

# the third-party decoders (../third_party) do not build warning-free
audio.o: audio.c audio.h log.h
	$(CC) -std=gnu11 -O2 -w -c audio.c -o $@

viradio.elf: main.c mem.c state.c label.c audio.o $(wildcard *.h)
	$(CC) -std=gnu11 -O2 -Wall -Wextra -Werror main.c mem.c state.c label.c audio.o -lkernel_sys -lSceSystemService -o $@

clean:
	rm -f audio.o viradio.elf

.PHONY: all clean
