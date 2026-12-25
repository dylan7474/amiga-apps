CC = $(HOME)/amiga-dev/toolchain/bin/m68k-amigaos-gcc
all: Fetch Telnet
Fetch: fetch.c
Telnet: telnet.c
Fetch Telnet:
	$(CC) -m68000 -O2 -Wall -Wno-pointer-sign -mcrt=nix13 -o $@ $<
clean:
	rm -f Fetch Telnet
.PHONY: all clean
