# Draws a 4-colour Workbench tool icon (0 grey, 1 black, 2 white, 3 blue)
import math,struct,sys
W,H=48,24
def pic(back,lit):                         # a round radar with a beam and two aircraft
    p=[[1]*W for _ in range(H)]
    for y in range(H):
        for x in range(W):
            dx,dy=(x-23.5)/2,y-11.5; r=math.hypot(dx,dy); a=math.degrees(math.atan2(dx,-dy))%360
            if r<11: p[y][x]=back
            if 10<=r<11 or 5<=r<5.7: p[y][x]=lit
            if r<10 and 20<a<50: p[y][x]=lit
    for x,y in((14,7),(32,16)):
        for a,b in((0,-1),(0,0),(0,1),(1,0),(-1,0),(2,0),(-2,0),(1,-1),(1,1)): p[y+b][x+a]=2 if lit!=2 else 3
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
open(sys.argv[1],'wb').write(o+img(pic(1,3))+img(pic(1,2)))
