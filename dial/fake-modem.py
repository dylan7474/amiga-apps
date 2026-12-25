# A pretend modem that loses known characters, to test Dial > Test the line.
# Start it, then: AMIGA_EXTRA="-s serial_port=TCP://127.0.0.1:15234 -s serial_direct=true" tools/hidden-amiga.sh start
import os,re,select,time
import socket
for _ in range(100):
    try: c=socket.create_connection(("127.0.0.1",15234),1);break
    except OSError: time.sleep(.5)
c.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);m=c.fileno();print("connected",flush=True)
drops={(960,16):[(100,8),(1001,16),(5000,1)],(960,1):[],(960,64):[(64,64),(640,64),(6400,64)],(3840,16):[(i*600+3,5) for i in range(1,13)],(11520,64):[]}
buf=b"";end=time.time()+240
def g(v): return bytes([65,97+v//676,97+v//26%26,97+v%26])
while time.time()<end:
    if not select.select([m],[],[],1)[0]: continue
    try: d=os.read(m,500)
    except OSError: continue
    os.write(m,d);buf+=d
    while b"\r" in buf:
        l,buf=buf.split(b"\r",1);l=l.strip().decode("latin-1");print(repr(l),flush=True)
        t=re.search(r"AT\+TEST=(\d+),(\d+)",l)
        if t:
            k=tuple(map(int,t.groups()));b=b"".join(g(i) for i in range(2048))
            for p,n in sorted(drops[k],reverse=True): b=b[:p]+b[p+n:]
            b=b"\r\n<"+b+b">"
            for i in range(0,len(b),32): os.write(m,b[i:i+32]);time.sleep(32/max(k[0],3000))
        if l: os.write(m,b"\r\nOK\r\n")
