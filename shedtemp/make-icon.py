# Draws a 4-colour Workbench tool icon, a thermometer (0 grey, 1 black, 2 white, 3 blue)
import struct,sys
W,H=48,24
def pic(level):
    p=[[0]*W for _ in range(H)]
    for y in range(H):
        for x in range(W):
            tube=(20<=x<=27 and 1<=y<=16); bulb=((x-23.5)/8)**2+((y-18.5)/4.6)**2<=1
            if tube or bulb: p[y][x]=1
            if (22<=x<=25 and 2<=y<=16) or ((x-23.5)/6)**2+((y-18.5)/3.6)**2<=1: p[y][x]=3 if y>=level else 2
    for y in (4,7,10,13):
        for x in range(30,36): p[y][x]=1
    return p
def img(p):
    d=b''
    for pl in(0,1):
        for r in p: d+=int(''.join(str(v>>pl&1) for v in r),2).to_bytes(W//8,'big')
    return struct.pack('>hhhhhIBBI',0,0,W,H,2,1,3,0,0)+d
g=struct.pack('>IhhhhHHHIIIiIHI',0,0,0,W,H+1,6,3,1,1,1,0,0,0,0,1)
N=0x80000000
o=struct.pack('>HH',0xE310,1)+g+struct.pack('>BBIIIIIII',3,0,0,0,N,N,0,0,16384)
open(sys.argv[1],'wb').write(o+img(pic(10))+img(pic(4)))
