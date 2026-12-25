# Draws a 4-colour Workbench tool icon (0 grey, 1 black, 2 white, 3 blue)
import struct,sys
W,H=48,24
def pic(bub,txt):                          # one of the aliens, twice as wide
    art="""....E... .....E.. ......BB W....BBB WW..BBEB WWW.BBBB .WWWBBBB ..WWBBBB ...WWBBB ..WW.BBB .WW...BB .W......""".split()
    p=[[1]*W for _ in range(H)]
    for y,l in enumerate(art):
        for x,c in enumerate(l+l[::-1]):
            v={'.':1,'E':2,'B':txt,'W':bub if bub!=txt else 2}[c]
            for a in(0,1):
                for b in(0,1): p[y*2+a][8+x*2+b]=v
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
