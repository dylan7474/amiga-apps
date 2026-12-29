# make = build, make run = build and start Workbench with this folder on it (disk "Dev")
CC     = $(HOME)/amiga-dev/toolchain/bin/m68k-amigaos-gcc
CFLAGS = -m68020 -O2 -Wall -Wno-pointer-sign -mcrt=nix20

all: SpeedCheck SpeedCheck.info

SpeedCheck: speedcheck.c
	$(CC) $(CFLAGS) -o $@ speedcheck.c -lamiga

SpeedCheck.info: make-icon.py
	python3 make-icon.py $@

run: all
	../tools/run-amiga.sh

clean:
	rm -f SpeedCheck SpeedCheck.info

.PHONY: all run clean
