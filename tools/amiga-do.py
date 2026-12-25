#!/usr/bin/env python3
"""Drives Amiberry through its control socket. Used by hidden-amiga.sh do ...

  dbl:X,Y click:X,Y down:X,Y drag:X,Y up:X,Y rdown:X,Y   mouse, in Workbench screen dots (1280 x 720)
  key:45        press a key (Amiga raw key code in hex: 45 = Esc, 40 = space, 4f/4e = left/right)
  ram:10        the same with the right Amiga key held (menu shortcuts)
  ctrl:1b shift:02   the same with Ctrl or Shift held
  wait:2.5      seconds          warp:1 / warp:0   run at full speed / normal speed
  shot:FILE.png take a picture   quit              close the emulator
"""
import os, socket, sys, time

def c(*a):
    s = socket.socket(socket.AF_UNIX); s.settimeout(5)
    s.connect(os.environ['XDG_RUNTIME_DIR'] + '/amiberry.sock')
    s.sendall(('\t'.join(map(str, a)) + '\n').encode())
    r = s.recv(4096).decode(errors='replace').strip(); s.close()
    if not r.startswith('OK'): print(*a, '->', r.replace('\t', ' ')[:60], file=sys.stderr)
    return r

def mouse(v, buttons):          # window is 1440 x 1136, the 1280 x 720 screen sits in the middle
    x, y = map(float, v.split(','))
    return c('SEND_MOUSE_ABS', round(x * 1.125), round(163 + y * 1.125), buttons)

def focus():
    if os.environ.get('DISPLAY') not in (None, ':0'):
        os.system("xdotool windowfocus $(xdotool search --name '[Aa]miberry' | tail -1) mousemove 960 600"); time.sleep(.4)

for a in sys.argv[1:] or [None]:
    if a is None: print(__doc__); break
    k, _, v = a.partition(':')
    if k in ('dbl', 'click'):
        for attempt in range(5):        # the window sometimes refuses a click: do it all again
            if k == 'dbl' or attempt: focus()
            ok = mouse(v, 0).startswith('OK'); time.sleep(.3)
            for _ in range(2 if k == 'dbl' else 1):
                ok = mouse(v, 1).startswith('OK') and ok; time.sleep(.1); mouse(v, 0); time.sleep(.12)
            if ok: break
            time.sleep(1)
        else: sys.exit('click refused: ' + a)
    elif k == 'down': mouse(v, 0); time.sleep(.4); mouse(v, 1); time.sleep(.2)
    elif k == 'drag': mouse(v, 1); time.sleep(.2)
    elif k == 'rdown': mouse(v, 2)
    elif k == 'up': mouse(v, 0)
    elif k in ('key', 'ram', 'ctrl', 'shift'):
        n = int(v, 16); keys = [(n, 1), (n, 0)]
        if k == 'ram': keys = [(0x67, 1)] + keys + [(0x67, 0)]
        if k == 'ctrl': keys = [(0x63, 1)] + keys + [(0x63, 0)]
        if k == 'shift': keys = [(0x60, 1)] + keys + [(0x60, 0)]
        for code, state in keys: c('SEND_KEY', code, state); time.sleep(.08)
    elif k == 'wait': time.sleep(float(v))
    elif k == 'warp': c('SET_WARP', v)
    elif k == 'shot': c('SCREENSHOT', os.path.abspath(v))
    elif k == 'quit': c('QUIT')
    else: sys.exit('unknown action ' + a)
