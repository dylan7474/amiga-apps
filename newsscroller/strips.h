/* The copper list: every row of text is one bitplane of its own, with its own place, speed and colour.
   No Amiga calls in here, so strips-test.c can try it on Linux.
   Places are counted in quarters of a low resolution pixel (q): 1280 q = the width of the screen. */
#include <stdint.h>
#define VIEWQ  1280
#define HIDDEN 64                /* q fetched to the left of the screen, so that a row can slide */
#define TOPLINE 0x2c
#define MAXROWS 12
#define LISTWORDS (2 * (40 + MAXROWS * 10))   /* 29 at the start and end, 10 for each row */

struct strip { uint32_t plane; int bytes; int y; int32_t q; uint16_t colour; };
struct look  { int wide, height, lines, fine; };   /* wide: 320 pixels; height of a row; lines of the screen; fine: AGA */

#define UNIT(l) ((l)->wide ? 4 : 2)                /* q in one pixel */

static uint16_t *put(uint16_t *c, int reg, uint16_t v) { *c++ = reg; *c++ = v; return c; }

static uint16_t *waitline(uint16_t *c, int v, int *past)
{
    if (v > 255 && !*past) { *c++ = 0xffdf; *c++ = 0xfffe; *past = 1; }
    *c++ = (v & 255) << 8 | 7; *c++ = 0xfffe;
    return c;
}

static int makelist(uint16_t *start, const struct look *l, const struct strip *s, int n, uint32_t nosprite, uint16_t back)
{
    uint16_t *c = start, on = l->wide ? 0x1201 : 0x9201;
    int i, past = 0, stop = TOPLINE + l->lines, row = l->wide ? 42 : 84, wordq = 16 * UNIT(l);
    c = put(c, 0x1fc, 0);                          /* FMODE */
    c = put(c, 0x100, 0x0201);
    c = put(c, 0x104, 0x0024);
    c = put(c, 0x106, 0x0c00);
    c = put(c, 0x10c, 0x0011);
    c = put(c, 0x08e, TOPLINE << 8 | 0x81);
    c = put(c, 0x090, (stop & 255) << 8 | 0xc1);
    c = put(c, 0x1e4, 0x2000 | (stop > 255 ? 0x100 : 0));
    c = put(c, 0x092, l->wide ? 0x30 : 0x34);      /* one step (8) early: the hidden part */
    c = put(c, 0x094, l->wide ? 0xd0 : 0xd4);
    c = put(c, 0x180, back);
    for (i = 0; i < 8; i++) {
        c = put(c, 0x120 + i * 4, nosprite >> 16);
        c = put(c, 0x122 + i * 4, nosprite & 0xffff);
    }
    for (i = 0; i < n; i++) {
        int32_t q = s[i].q < HIDDEN ? 0 : s[i].q - HIDDEN;
        int32_t word = (q + wordq - 1) / wordq;
        int late = word * wordq - q;               /* 0 .. wordq-1 to the right */
        uint32_t p = s[i].plane + word * 2;
        if (!l->fine) late &= ~3;
        c = waitline(c, TOPLINE + s[i].y - 1, &past);
        c = put(c, 0x0e0, p >> 16);
        c = put(c, 0x0e2, p & 0xffff);
        c = put(c, 0x102, (late >> 2 & 15) | (late & 3) << 8);
        c = put(c, 0x108, s[i].bytes - row);
        c = put(c, 0x182, s[i].colour);
        c = waitline(c, TOPLINE + s[i].y, &past);
        c = put(c, 0x100, on);
        c = waitline(c, TOPLINE + s[i].y + l->height, &past);
        c = put(c, 0x100, 0x0201);
    }
    *c++ = 0xffff; *c++ = 0xfffe;
    return c - start;
}
