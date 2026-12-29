# make = build, make run = build and start Workbench with this repo on it (disk "Dev")
CC     = $(HOME)/amiga-dev/toolchain/bin/m68k-amigaos-gcc
CFLAGS = -m68020 -O2 -Wall -Wno-pointer-sign -mcrt=nix20

all: FormDemo FormDemo.info

FormDemo: formdemo.c
	$(CC) $(CFLAGS) -o $@ $<

FormDemo.info: make-icon.py
	python3 make-icon.py $@

run: all
	../tools/run-amiga.sh

clean:
	rm -f FormDemo FormDemo.info

.PHONY: all run clean
