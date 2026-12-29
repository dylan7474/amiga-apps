# NewsScroller for the Amiga 1200
Rows of BBC headlines, each with its own speed and colour. From the idea of dylan7474/newsScroller, but new code.
Since 0.3 the Amiga gets the news itself, over https. It needs only the network (Internet drawer: AmiTCP) and a clock with the right date.

- `news.c` picture and keys; `strips.h` the copper list; `net.c` the visit to the BBC (own process, every 15 minutes, 1 minute after a failure);
  `web.h` https with BearSSL; `feed.h` RSS to Latin-1 lines; `roots.h` the companies that may vouch for the BBC (certificates).
- `bearssl/` = BearSSL 0.6 (MIT licence), unchanged, only src and inc. Its TLS is 1.2: if the BBC stops that, this stops too.
- The random numbers are weak on purpose (no good source on the Amiga). Fine for public news: do not use this for passwords.
- `make -j4`; `make test` after every change (`test-68` runs the https part as a 68020 program and needs `amiga-run`: vamos from amitools); `make live` = the real BBC, from Linux.
  On the real Amiga: `make build/nettest`, then `execute test/nettest-script` (measured 2026-12-29: about 5 seconds a visit).
- Keys: Space pause, 1 2 3 letters, + - speed, Esc stop. A red OFFLINE line: the last visits failed, the old headlines stay.
