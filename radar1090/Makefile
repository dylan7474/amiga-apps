# make = build
CC     = $(HOME)/amiga-dev/toolchain/bin/m68k-amigaos-gcc
CFLAGS = -m68020 -O2 -Wall -Wno-pointer-sign -mcrt=nix20

all: Radar1090 Radar1090.info

Radar1090: radar.c net.c parse.c net.h planes.h tables.h
	$(CC) $(CFLAGS) -o $@ radar.c net.c parse.c -lamiga

tables.h: make-tables.py
	python3 make-tables.py > $@

Radar1090.info: make-icon.py
	python3 make-icon.py $@

clean:
	rm -f Radar1090 Radar1090.info tables.h

.PHONY: all clean
