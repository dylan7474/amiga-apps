# Radar1090 for the Amiga

Live aircraft on an Amiga 1200, from a dump1090 receiver on your network. Based on
[radar1090](https://github.com/dylan7474/radar1090), with new drawing, sound and network code.

Needs Workbench 3.1, the AGA chips and an internet connection (`bsdsocket.library`).
Copy `Radar1090.settings.example` to `Radar1090.settings`, beside the program, and put the address of your receiver in it.

| Key | |
|---|---|
| Up / Down | range, 5 to 300 km |
| Left / Right | alert distance: aircraft that will pass this close are marked `>` and flash |
| + / - | volume of the beeps (low, middle or high pitch = height of the aircraft) |
| M | + and - change the speed of the beam instead |
| L | names on or off |
| Esc or Q | quit |

![Radar1090 with made-up aircraft](../docs/radar1090.png)

The beam and the fading aircraft are only changing colours, so there is very little to draw.
