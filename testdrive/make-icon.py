# Draws a 4-colour Workbench tool icon (0 grey, 1 black, 2 white, 3 blue)
import struct,sys
W,H=48,24
def pic(bub,txt):                          # a chequered ball
    import math
    p=[[0]*W for _ in range(H)]
    for y in range(H):
        for x in range(W):
            dx=(x-W/2+.5)/22; dy=(y-H/2+.5)/11.5; r=math.hypot(dx,dy)
            if r>1: continue
            if r>.93: p[y][x]=1; continue
            lat=math.asin(dy); lon=math.asin(max(-1,min(1,dx/math.cos(lat))))
            p[y][x]=bub if (math.floor(lat*2.6)+math.floor(lon*2.6))%2 else txt
    return p
def img(p):
    d=b''
    for pl in(0,1):
        for r in p:
            d+=int(''.join(str(v>>pl&1) for v in r),2).to_bytes(W//8,'big')
    return struct.pack('>hhhhhIBBI',0,0,W,H,2,1,3,0,0)+d
g=struct.pack('>IhhhhHHHIIIiIHI',0,0,0,W,H+1,6,3,1,1,1,0,0,0,0,1)   # select picture, WB 2.0+ icon
assert len(g)==44
NOPOS=0x80000000
o=struct.pack('>HH',0xE310,1)+g+struct.pack('>BBIIIIIII',3,0,0,0,NOPOS,NOPOS,0,0,8192)
assert len(o)==78
open(sys.argv[1],'wb').write(o+img(pic(2,3))+img(pic(3,2)))
