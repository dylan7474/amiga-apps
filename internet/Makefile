CC = $(HOME)/amiga-dev/toolchain/bin/m68k-amigaos-gcc
all: Fetch Telnet Drive NetTime PicoCheck
Fetch: fetch.c
Telnet: telnet.c
Drive: drive.c
NetTime: nettime.c
PicoCheck: picocheck.c
Fetch Telnet Drive NetTime PicoCheck:
	$(CC) -m68000 -O2 -Wall -Wno-pointer-sign -mcrt=nix13 -o $@ $<
clean:
	rm -f Fetch Telnet Drive NetTime PicoCheck
.PHONY: all clean
