CC = $(HOME)/amiga-dev/toolchain/bin/m68k-amigaos-gcc
CFLAGS = -m68020 -O2 -Wall -Wno-pointer-sign -Wno-misleading-indentation -mcrt=nix20
TerminalApp: terminal.c vt.h glyphs.h
	$(CC) $(CFLAGS) -o $@ terminal.c -s
test: vt-test.c vt.h
	gcc -g -Wall -Wno-pointer-sign -fsanitize=address,undefined -o vt-test vt-test.c && ASAN_OPTIONS=detect_leaks=0 ./vt-test
clean:
	rm -f TerminalApp
.PHONY: clean test
