# Draws a 4-colour Workbench tool icon (0 grey, 1 black, 2 white, 3 blue)
import struct,sys
W,H=48,24
def pic(bub,txt):                          # rows of news at different places
    p=[[1]*W for _ in range(H)]
    for y,words in((3,((4,14),(17,26),(29,44))),(8,((12,20),(23,40))),(13,((2,10),(13,30),(33,38))),(18,((18,30),(33,46)))):
        for a,b in words:
            for x in range(a,b):
                for d in(0,1,2): p[y+d][x]=txt if y%2 else bub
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
