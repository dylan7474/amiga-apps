# make = build, make run = build and start Workbench with this repo on it (disk "Dev")
CC     = $(HOME)/amiga-dev/toolchain/bin/m68k-amigaos-gcc
CFLAGS = -m68000 -O2 -Wall -Wno-pointer-sign -mcrt=nix13

all: Dial Dial.info

Dial: dial.c
	$(CC) $(CFLAGS) -o $@ $<

Dial.info: make-icon.py
	python3 make-icon.py $@

run: all
	../tools/run-amiga.sh

clean:
	rm -f Dial Dial.info

.PHONY: all run clean
