CC = $(HOME)/amiga-dev/toolchain/bin/m68k-amigaos-gcc
CFLAGS = -m68020 -O2 -Wall -Wno-pointer-sign -mcrt=nix20
OpencodeApp: opencodeapp.c
	$(CC) $(CFLAGS) -o $@ $<
clean:
	rm -f OpencodeApp
.PHONY: clean
