/* A small pretend Amiga display: runs the copper list and compares every pixel with where the text should be. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../strips.h"
#define BYTES 512
static uint8_t mem[MAXROWS * BYTES * 24 + 4096], seen[320][VIEWQ];
static uint16_t cop[LISTWORDS + 2], colour[320];
static long bad;
static void no(const char *t, long a, long b) { if (bad++ < 10) printf("WRONG: %s (%ld, %ld)\n", t, a, b); }

static void show(int words)
{
    uint16_t r[256] = {0}; int pc = 0, v, x, ended = 0; uint32_t p = 0;
    memset(seen, 0, sizeof seen);
    for (v = 0; v < 312; v++) {
        int h = 0;
        while (!ended) {
            uint16_t a = cop[pc], b = cop[pc + 1];
            if (pc >= words) { no("ran past the end", pc, words); ended = 1; break; }
            if (a == 0xffff) { ended = 1; break; }
            if (a & 1) {
                int wv = a >> 8, wh = a & 0xfe;
                if (b != 0xfffe) no("odd wait", a, b);
                if ((v & 255) < wv) break;
                if ((v & 255) == wv && h < wh) h = wh;
                if (a == 0xffdf) { pc += 2; h = 228; break; }       /* the end of line 255 */
                pc += 2; h += 4; continue;
            }
            if (h > 220) break;
            r[a / 2] = b; pc += 2; h += 4;
            if (a == 0xe0) p = (p & 0xffff) | (uint32_t)b << 16;
            if (a == 0xe2) p = (p & 0xffff0000) | b;
            if (a == 0x100 && (b & 0x7000) && h >= r[0x92 / 2]) no("switched on too late", v, h);
        }
        if ((r[0x100 / 2] >> 12 & 7) == 1 && v >= 0x2c) {
            int hires = r[0x100 / 2] >> 15, unit = hires ? 2 : 4;
            int n = ((r[0x94 / 2] - r[0x92 / 2]) / 8 + 1) * (hires ? 2 : 1);
            int left = ((hires ? 0x3c : 0x38) - r[0x92 / 2]) * 8;    /* q before the edge; one clock = 8 q */
            int d = (r[0x102 / 2] & (hires ? 7 : 15)) * 4 + (r[0x102 / 2] >> 8 & 3);
            if (p + n * 2 > sizeof mem) { no("reads outside", p, v); return; }
            for (x = 0; x < VIEWQ; x++) {
                int bit = (x + left - d);
                if (bit < 0 || bit / unit >= n * 16) { no("nothing fetched", x, v); continue; }
                bit /= unit;
                seen[v][x] = 1 + (mem[p + bit / 8] >> (7 - bit % 8) & 1);
            }
            colour[v] = r[0x182 / 2];
            p += n * 2 + (int16_t)r[0x108 / 2];
        }
    }
    if (!ended) no("the list never ended", pc, words);
}

int main(void)
{
    struct look looks[] = { {0,18,256,1}, {0,24,256,1}, {1,24,256,1}, {0,24,200,1}, {0,24,256,0}, {1,24,256,0} };
    int k, i, t, v, x, n; long pictures = 0;
    for (i = 0; i < (int)sizeof mem; i++) mem[i] = rand() >> 7;
    for (k = 0; k < 6; k++) {
        struct look *l = &looks[k]; int unit = UNIT(l), pitch = l->height + (l->height > 20 ? 4 : 3);
        n = l->lines / pitch; if (n > MAXROWS) n = MAXROWS;
        for (t = 0; t < 150; t++) {
            struct strip s[MAXROWS]; int words, used = 0;
            for (i = 0; i < n; i++) {
                s[i].plane = i * BYTES * 24; s[i].bytes = BYTES; s[i].y = 2 + i * pitch; s[i].colour = 0x100 + i;
                s[i].q = HIDDEN + (t < 70 ? t : rand() % (4096 * unit - VIEWQ - 2 * HIDDEN));
            }
            words = makelist(cop, l, s, n, 0x12345678, 0x111);
            if (words > LISTWORDS) no("list too long", words, LISTWORDS);
            show(words); pictures++;
            for (i = 0; i < n; i++) for (v = 0; v < l->height; v++) {
                int line = TOPLINE + s[i].y + v; used++;
                if (colour[line] != s[i].colour) no("colour", line, i);
                for (x = 0; x < VIEWQ; x++) {
                    int q = s[i].q; if (!l->fine) q = (q + 3) & ~3;
                    if (!l->fine) q = s[i].q + (( -s[i].q) & 3);
                    int b = (q + x) / unit;
                    if (seen[line][x] != 1 + (mem[s[i].plane + v * BYTES + b / 8] >> (7 - b % 8) & 1)) no("pixel", line, x);
                }
            }
            for (v = 0; v < 312; v++) used -= seen[v][0] != 0;
            if (used) no("lines shown", used, k);
        }
    }
    printf(bad ? "%ld WRONG\n" : "strips: all good, %ld pictures\n", bad ? bad : pictures);
    return bad != 0;
}
