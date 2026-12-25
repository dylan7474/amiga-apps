CC = $(HOME)/amiga-dev/toolchain/bin/m68k-amigaos-gcc
all: Fetch Telnet Drive NetTime
Fetch: fetch.c
Telnet: telnet.c
Drive: drive.c
NetTime: nettime.c
Fetch Telnet Drive NetTime:
	$(CC) -m68000 -O2 -Wall -Wno-pointer-sign -mcrt=nix13 -o $@ $<
clean:
	rm -f Fetch Telnet Drive NetTime
.PHONY: all clean
