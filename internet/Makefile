CC = $(HOME)/amiga-dev/toolchain/bin/m68k-amigaos-gcc
all: Fetch Telnet Drive
Fetch: fetch.c
Telnet: telnet.c
Drive: drive.c
Fetch Telnet Drive:
	$(CC) -m68000 -O2 -Wall -Wno-pointer-sign -mcrt=nix13 -o $@ $<
clean:
	rm -f Fetch Telnet Drive
.PHONY: all clean
