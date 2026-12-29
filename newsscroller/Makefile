# make = build, make test = everything on Linux, and the https part as a 68020 program too, make live = the real BBC from Linux
TC     = $(HOME)/amiga-dev/toolchain/bin/m68k-amigaos-
CFLAGS = -m68020 -O2 -Wall -Wno-pointer-sign -mcrt=nix20
BEAR   = -DBR_USE_UNIX_TIME=0 -DBR_USE_URANDOM=0 -DBR_LE_UNALIGNED=0 -DBR_64=0
HOSTC  = cc -O1 -g -Wall -Wno-pointer-sign -Wno-unused-function -fsanitize=address,undefined -Ibearssl/inc
SRC    = $(wildcard bearssl/src/*.c bearssl/src/*/*.c)
O68    = $(SRC:bearssl/src/%.c=build/68/%.o)
OLX    = $(SRC:bearssl/src/%.c=build/lx/%.o)

all: NewsScroller NewsScroller.info

NewsScroller: news.c net.c net.h strips.h web.h feed.h roots.h build/bear68.a
	$(TC)gcc $(CFLAGS) -Ibearssl/inc -s -o $@ news.c net.c build/bear68.a -lamiga

build/68/%.o: bearssl/src/%.c
	@mkdir -p $(@D); $(TC)gcc $(CFLAGS) $(BEAR) -Ibearssl/inc -Ibearssl/src -c $< -o $@
build/lx/%.o: bearssl/src/%.c
	@mkdir -p $(@D); cc -O1 -Ibearssl/inc -Ibearssl/src -c $< -o $@
build/bear68.a: $(O68)
	@$(TC)ar rcs $@ $^
build/bearlx.a: $(OLX)
	@ar rcs $@ $^

NewsScroller.info: make-icon.py
	python3 make-icon.py $@

test: test-strips test-web test-68
test-strips: test/strips-test.c strips.h
	$(HOSTC) -o build/strips-test $< && build/strips-test
test-web: test/web-test.c build/bearlx.a
	$(HOSTC) -o build/web-test $^ && build/web-test test/answer.txt spoil
test-68: test/web-test.c build/bear68.a
	$(TC)gcc $(CFLAGS) -Wno-unused-function -Ibearssl/inc -o build/web-test-68 $^ && amiga-run build/web-test-68
live: test/live.c build/bearlx.a
	$(HOSTC) -o build/live $^ && build/live && build/live both
build/nettest: test/nettest.c net.c net.h web.h feed.h roots.h build/bear68.a      # for the real Amiga: execute test/nettest-script
	$(TC)gcc $(CFLAGS) -Ibearssl/inc -s -o $@ test/nettest.c net.c build/bear68.a -lamiga

clean:
	rm -rf build NewsScroller NewsScroller.info

.PHONY: all test test-strips test-web test-68 live clean
