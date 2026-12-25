# make-icon.py FILE.info [TOOLTYPE...]: a Workbench icon for a script: a globe. It is opened by C:IconX.
import math, struct, sys
W, H = 48, 24
def pic(sea, line):
    p = [[0] * W for _ in range(H)]
    for y in range(H - 1):
        for x in range(W):
            dx, dy = (x - 23.5) / 20, (y - 11) / 11      # the dots are taller than wide
            r = dx * dx + dy * dy
            if r > 1: continue
            edge = r > .86
            lon = abs(dx) / max(.05, math.sqrt(max(0, 1 - dy * dy)))
            p[y][x] = 1 if edge else line if y in (5, 11, 17) or abs(dx) < .04 or abs(lon - .55) < .07 else sea
    return p
def img(p):
    d = b''.join(int(''.join(str(v >> pl & 1) for v in r), 2).to_bytes(W // 8, 'big') for pl in (0, 1) for r in p)
    return struct.pack('>hhhhhIBBI', 0, 0, W, H, 2, 1, 3, 0, 0) + d
def text(s): b = s.encode('latin-1') + b'\0'; return struct.pack('>I', len(b)) + b
# DELAY is how long the window stays at the end, in 1/50 s. 0 would mean: until somebody presses Ctrl-C
# A WINDOW=... given on the command line takes the place of the usual small one
types = ([] if any(t.startswith('WINDOW=') for t in sys.argv[2:]) else ['WINDOW=CON:0/245/640/110/Starting/CLOSE']) + ['DELAY=100'] + sys.argv[2:]
g = struct.pack('>IhhhhHHHIIIiIHI', 0, 0, 0, W, H + 1, 6, 3, 1, 1, 1, 0, 0, 0, 0, 1)
NOPOS = 0x80000000
o = struct.pack('>HH', 0xE310, 1) + g + struct.pack('>BBIIIIIII', 4, 0, 1, 1, NOPOS, NOPOS, 0, 0, 20000)
open(sys.argv[1], 'wb').write(o + img(pic(3, 2)) + img(pic(2, 3)) + text('C:IconX') + struct.pack('>I', 4 * (len(types) + 1)) + b''.join(map(text, types)))
