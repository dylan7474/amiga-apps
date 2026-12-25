# pretend gamepad: reads lines "x fire" (x -1/0/1) from the fifo, ends on "end" or after 3 minutes
import evdev,sys,signal,os
from evdev import ecodes as e,AbsInfo
signal.alarm(180)
a=AbsInfo(0,-32767,32767,0,0,0)
btn=[e.BTN_SOUTH,e.BTN_EAST,e.BTN_NORTH,e.BTN_WEST,e.BTN_TL,e.BTN_TR,e.BTN_SELECT,e.BTN_START,e.BTN_MODE,e.BTN_THUMBL,e.BTN_THUMBR]
u=evdev.UInput({e.EV_KEY:btn,e.EV_ABS:[(e.ABS_X,a),(e.ABS_Y,a),(e.ABS_RX,a),(e.ABS_RY,a),(e.ABS_HAT0X,AbsInfo(0,-1,1,0,0,0)),(e.ABS_HAT0Y,AbsInfo(0,-1,1,0,0,0))]},name='Microsoft X-Box 360 pad',vendor=0x45e,product=0x28e,version=0x110,bustype=3)
while True:
    for l in open(sys.argv[1]):
        if l.startswith('end'): u.close();sys.exit()
        x,f=map(int,l.split());u.write(e.EV_ABS,e.ABS_X,x*32767);u.write(e.EV_ABS,e.ABS_HAT0X,x);u.write(e.EV_KEY,e.BTN_SOUTH,f);u.syn()
