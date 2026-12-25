# Writes tables.h: a sine wave and an arcsine curve, so the Amiga needs no slow maths
import math
def arr(name,v): return "static const signed char %s[%d] = {\n%s\n};\n"%(name,len(v),"\n".join("  "+",".join(map(str,v[i:i+16]))+"," for i in range(0,len(v),16)))
print("/* Made by make-tables.py */")
print(arr("sine",[round(127*math.sin(2*math.pi*i/256)) for i in range(256)]))
print(arr("arcsin",[round(64*math.asin(i/128)/(math.pi/2)) for i in range(129)]))
