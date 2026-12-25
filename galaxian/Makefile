# make = build, make run = build and start Workbench with this folder on it (disk "Dev")
CC     = $(HOME)/amiga-dev/toolchain/bin/m68k-amigaos-gcc
CFLAGS = -m68020 -O2 -Wall -Wno-pointer-sign -mcrt=nix20

all: Galaxian Galaxian.info

Galaxian: galaxian.c sprites.h
	$(CC) $(CFLAGS) -o $@ galaxian.c -lamiga

sprites.h: make-sprites.py
	python3 make-sprites.py > $@

Galaxian.info: make-icon.py
	python3 make-icon.py $@

run: all
	../tools/run-amiga.sh

clean:
	rm -f Galaxian Galaxian.info sprites.h

.PHONY: all run clean
