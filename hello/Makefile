# make = build, make run = build and start Workbench with this repo on it (disk "Dev")
CC     = $(HOME)/amiga-dev/toolchain/bin/m68k-amigaos-gcc
CFLAGS = -m68020 -O2 -Wall -mcrt=nix20

all: hello hello.info

hello: hello.c
	$(CC) $(CFLAGS) -o $@ $<

hello.info: make-icon.py
	python3 make-icon.py $@

run: all
	../tools/run-amiga.sh

clean:
	rm -f hello hello.info

.PHONY: all run clean
