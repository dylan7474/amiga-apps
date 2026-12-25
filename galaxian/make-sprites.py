# Draws the pictures (left half as text, mirrored) and writes sprites.h
import math,random
random.seed(7)
C={'.':0,'w':1,'r':2,'y':3,'c':4,'b':5,'p':6,'o':7}
flag=("""
.......y
......yy
r.....yy
rr...yyy
rrr..yry
.rrryyyy
..rryyyy
...bbyyy
..bb.byy
.bb...by
.b......
........""","""
.......y
......yy
......yy
.....yyy
..r..yry
..rryyyy
.rrryyyy
.rrbbyyy
.r.b.byy
...b..by
...b....
........""")
bug=("""
....E...
.....E..
......BB
W....BBB
WW..BBEB
WWW.BBBB
.WWWBBBB
..WWBBBB
...WWBBB
..WW.BBB
.WW...BB
.W......""","""
....E...
.....E..
......BB
.....BBB
....BBEB
...WBBBB
..WWBBBB
.WWWBBBB
.WW.WBBB
.W..WBBB
.W.W..BB
...W....""")
ship="""
.......w
.......w
......ww
......wr
......wr
......ww
r.....ww
r....www
w....wcw
w...wwcw
ww.wwwww
wwwwwwww
wwbwwwww
w.bb.www
r..b..rr
........"""
mini="""
.......w
......ww
......wr
....r.ww
....wwww
....wwww
....r.rr"""
def art(t,m={}):
    for k,v in m.items(): t=t.replace(k,v)
    g=[[C[c] for c in l+l[::-1]] for l in t.strip('\n').split('\n')]
    return g+[[0]*16 for _ in range(16-len(g))]
def flip(g): return g[:12][::-1]+g[12:]
cells=[]
aliens=[art(f) for f in flag]
for B,W,E in(('r','y','c'),('p','b','y'),('c','b','r')): aliens+=[art(f,{'B':B,'W':W,'E':E}) for f in bug]
cells+=aliens+[flip(a) for a in aliens]
cells+=[art(ship),art(mini)]
for k in range(4):                        # explosion
    g=[[0]*16 for _ in range(16)]
    for _ in range((26,46,40,18)[k]):
        a=random.random()*2*math.pi; r=(2,4.5,6.5,7.5)[k]*(random.random()**.4 if k<2 else .6+.4*random.random())
        x=round(7.5+r*math.cos(a)); y=round(7.5+r*math.sin(a)); c=random.choice(('wwy','yyo','yor','rrp')[k])
        for dx in(0,1):
            if 0<=x+dx<16 and 0<=y<16: g[y][x+dx]=C[c]
    cells.append(g)
b=[[0]*16 for _ in range(16)]
for y in range(6): b[y][0]=b[y][1]=3 if y<4 else 7
for y in range(5): b[y][8]=b[y][9]=1 if y&1 else 2      # bomb is at x 8
cells.append(b)
print("/* Made by make-sprites.py: %d pictures of 16 x 16 dots, 3 bitplanes each */"%len(cells))
print("#define PICTURES %d"%len(cells))
print("static const unsigned short pictures[PICTURES][3][16] = {")
for g in cells: print(" {"+",\n  ".join("{"+",".join("0x%04x"%sum(((v>>p)&1)<<(15-x) for x,v in enumerate(r)) for r in g)+"}" for p in range(3))+"},")
print("};")
print("static const signed char sine[256] = {"+",".join(str(round(127*math.sin(2*math.pi*i/256))) for i in range(256))+"};")
