# make = build, make run = build and start Workbench with this folder on it (disk "Dev")
CC     = $(HOME)/amiga-dev/toolchain/bin/m68k-amigaos-gcc
CFLAGS = -m68020 -O2 -Wall -Wno-pointer-sign -mcrt=nix20

all: TestDrive TestDrive.info

TestDrive: testdrive.c tables.h
	$(CC) $(CFLAGS) -o $@ testdrive.c -lamiga

tables.h: make-tables.py
	python3 make-tables.py > $@

TestDrive.info: make-icon.py
	python3 make-icon.py $@

run: all
	../tools/run-amiga.sh

clean:
	rm -f TestDrive TestDrive.info tables.h

.PHONY: all run clean
