# make = build, make run = build and start Workbench with this folder on it (disk "Dev")
CC     = $(HOME)/amiga-dev/toolchain/bin/m68k-amigaos-gcc
CFLAGS = -m68020 -O2 -Wall -Wno-pointer-sign -mcrt=nix20

all: SoundCheck SoundCheck.info

SoundCheck: soundcheck.c ../galaxian/galaxian.c ../galaxian/sprites.h
	$(CC) $(CFLAGS) -o $@ soundcheck.c -lamiga

../galaxian/sprites.h:
	$(MAKE) -C ../galaxian sprites.h

SoundCheck.info: make-icon.py
	python3 make-icon.py $@

run: all
	../tools/run-amiga.sh

clean:
	rm -f SoundCheck SoundCheck.info

.PHONY: all run clean
