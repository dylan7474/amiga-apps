CC = $(HOME)/amiga-dev/toolchain/bin/m68k-amigaos-gcc
CFLAGS = -m68020 -O2 -Wall -Wno-pointer-sign -mcrt=nix20
all: ShedTemp ShedTemp.info
ShedTemp: shedtemp.c
	$(CC) $(CFLAGS) -o $@ $<
ShedTemp.info: make-icon.py
	python3 make-icon.py $@
clean:
	rm -f ShedTemp ShedTemp.info
.PHONY: all clean
