#!/usr/bin/env python3
"""make-lha.py OUT.lha DRAWER     packs a drawer, and its icon DRAWER.info if there is one, for the Amiga. Stored, not made smaller: any LhA can unpack it."""
import os, struct, sys, time
def crc(d):
    c = 0
    for b in d:
        c ^= b
        for _ in range(8): c = c >> 1 ^ (0xA001 if c & 1 else 0)
    return c
out, top = sys.argv[1], sys.argv[2].rstrip('/'); base = os.path.dirname(os.path.abspath(top)); a = b''
icon = [(base, None, [os.path.basename(top) + '.info'])] if os.path.exists(top + '.info') else []
for d, _, files in icon + sorted(os.walk(top)):
    for f in sorted(files):
        p = os.path.join(d, f); data = open(p, 'rb').read(); name = os.path.relpath(p, base).encode('latin-1'); t = time.localtime(os.path.getmtime(p))
        stamp = (t.tm_year - 1980) << 25 | t.tm_mon << 21 | t.tm_mday << 16 | t.tm_hour << 11 | t.tm_min << 5 | t.tm_sec // 2
        h = b'-lh0-' + struct.pack('<IIIBBB', len(data), len(data), stamp, 0, 0, len(name)) + name + struct.pack('<H', crc(data))
        a += bytes([len(h), sum(h) & 255]) + h + data
open(out, 'wb').write(a + b'\0')
