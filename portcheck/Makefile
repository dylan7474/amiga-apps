# make = build, make run = build and start Workbench with this repo on it (disk "Dev")
CC     = $(HOME)/amiga-dev/toolchain/bin/m68k-amigaos-gcc
CFLAGS = -m68000 -O2 -Wall -Wno-pointer-sign -mcrt=nix13

all: PortCheck PortCheck.info

PortCheck: portcheck.c
	$(CC) $(CFLAGS) -o $@ $<

PortCheck.info: make-icon.py
	python3 make-icon.py $@

run: all
	../tools/run-amiga.sh

clean:
	rm -f PortCheck PortCheck.info

.PHONY: all run clean
