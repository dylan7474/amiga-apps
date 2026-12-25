# Draws a 4-colour Workbench tool icon (0 grey, 1 black, 2 white, 3 blue)
import struct,sys
W,H=48,24
def pic(bub,txt):
    p=[[0]*W for _ in range(H)]
    for y in range(0,18):
        for x in range(0,W-1):
            corner=(x in(0,W-2) and y in(0,1,16,17)) or (x in(1,W-3) and y in(0,17))
            if corner: continue
            edge=x in(0,W-2) or y in(0,17) or (x in(1,W-3) and y in(1,16))
            p[y][x]=1 if edge else bub
    for i in range(6):                      # speech bubble tail
        for x in range(10,17-i): p[17+i][x]=bub if 10<x<16-i else 1
    F={'P':"11110 10001 10001 11110 10000 10000 10000",'R':"11110 10001 10001 11110 10100 10010 10001",'T':"11111 00100 00100 00100 00100 00100 00100",'D':"11110 10001 10001 10001 10001 10001 11110",'I':"01110 00100 00100 00100 00100 00100 01110",'A':"01110 10001 10001 11111 10001 10001 10001",'H':"10001 10001 10001 11111 10001 10001 10001",'E':"11111 10000 10000 11110 10000 10000 11111",
       'L':"10000 10000 10000 10000 10000 10000 11111",'O':"01110 10001 10001 10001 10001 10001 01110"}
    for n,c in enumerate("PORT"):
        for r,row in enumerate(F[c].split()):
            for k,b in enumerate(row):
                if b=='1': p[5+r][10+n*7+k]=txt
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
