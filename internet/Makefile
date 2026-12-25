CC = $(HOME)/amiga-dev/toolchain/bin/m68k-amigaos-gcc
all: Fetch Telnet Drive NetTime PicoCheck PicoUpdate
Fetch: fetch.c
Telnet: telnet.c
Drive: drive.c
NetTime: nettime.c
PicoCheck: picocheck.c
PicoUpdate: picoupdate.c
Fetch Telnet Drive NetTime PicoCheck PicoUpdate:
	$(CC) -m68000 -O2 -Wall -Wno-pointer-sign -mcrt=nix13 -o $@ $<
clean:
	rm -f Fetch Telnet Drive NetTime PicoCheck PicoUpdate
.PHONY: all clean
