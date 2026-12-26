#!/usr/bin/env python3
# make-icon.py FILE.info: the Workbench icon of Terminal: a screen with "> _". It opens the script beside it with C:IconX
# make-icon.py FILE.info drawer: the icon of the drawer it lives in
import struct, sys
W, H = 48, 24
def pic(back, ink):
    p = [[0] * W for _ in range(H)]
    for y in range(1, 20):
        for x in range(3, 45): p[y][x] = 1 if y in (1, 19) or x in (3, 4, 43, 44) else 2 if y in (2, 18) or x in (5, 6, 41, 42) else back
    for i in range(4):
        for x in (0, 1): p[6 + i][11 + 2 * i + x] = p[12 - i][11 + 2 * i + x] = ink
    for x in range(21, 31): p[13][x] = ink
    for y in (20, 21):
        for x in range(14, 34): p[y][x] = 1
    return p
def drawer(front, ink):
    p = [[0] * W for _ in range(H)]
    for y in range(3, 22):
        for x in range(3, 45):
            if y < 6 and x > 20: continue                       # the tab
            p[y][x] = 1 if y in (3, 21) or x in (3, 4, 43, 44) or (y == 6 and x > 19) or (y < 7 and x in (19, 20)) else front
    for i in range(3):
        for x in (0, 1): p[10 + i][15 + 2 * i + x] = p[14 - i][15 + 2 * i + x] = ink
    for x in range(23, 32): p[15][x] = ink
    return p
def img(p):
    d = b''.join(int(''.join(str(v >> pl & 1) for v in r), 2).to_bytes(W // 8, 'big') for pl in (0, 1) for r in p)
    return struct.pack('>hhhhhIBBI', 0, 0, W, H, 2, 1, 3, 0, 0) + d
def text(s): b = s.encode('latin-1') + b'\0'; return struct.pack('>I', len(b)) + b
isdrawer = len(sys.argv) > 2
types = ['WINDOW=CON:0/200/640/56/Terminal/CLOSE', 'DELAY=10']
g = struct.pack('>IhhhhHHHIIIiIHI', 0, 0, 0, W, H + 1, 6, 3, 1, 1, 1, 0, 0, 0, 0, 1)
o = struct.pack('>HH', 0xE310, 1) + g + struct.pack('>BBIIIIIII', 2 if isdrawer else 4, 0, not isdrawer, not isdrawer, 0x80000000, 0x80000000, isdrawer, 0, 0 if isdrawer else 20000)
if isdrawer:                                                    # its window: place, size and the rest of a NewWindow; then the view
    win = struct.pack('>hhhhBBIIIIIIIhhHHH', 40, 40, 400, 110, 255, 255, 0, 0x0200127f, 0, 0, 0, 0, 0, 94, 65, 65535, 65535, 1) + struct.pack('>ii', 0, 0)
    open(sys.argv[1], 'wb').write(o + win + img(drawer(3, 1)) + img(drawer(1, 2)) + struct.pack('>IH', 0, 0)); sys.exit()
open(sys.argv[1], 'wb').write(o + img(pic(1, 2)) + img(pic(1, 3)) + text('C:IconX') + struct.pack('>I', 4 * (len(types) + 1)) + b''.join(map(text, types)))
