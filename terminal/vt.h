/* The screen of a modern terminal (what Linux calls xterm-256color): UTF-8, colours, scrolling, a second screen, scroll back.
   Only memory here, no drawing and no Amiga: the program looks at `row[]` and the dirty marks. Tested on Linux with vt-test.c */
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#define MAXC 200
#define MAXR 100
#define BACK 600
enum { BOLD = 1, DIM = 2, UNDER = 4, REV = 8, HIDE = 16 };
enum { FG = 16, BG = 17 };                       /* the colours when none was asked for */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned long u32;
typedef struct { u16 ch; u8 fg, bg, at; } Cell;  /* ch 0 = second half of a wide character */
typedef struct { Cell c[MAXC]; } Row;

#define NCOL 26
static const u8 pal[NCOL][3] = {                   /* easy to read on black */
  {0,0,0},{205,60,60},{60,190,60},{205,170,50},{80,130,235},{190,90,190},{60,185,190},{200,200,200},
  {120,120,120},{255,110,100},{110,235,110},{255,225,110},{130,180,255},{255,140,235},{120,240,240},{255,255,255},
  {255,255,255},{0,0,0},
  {55,55,55},{120,40,45},{30,85,40},{35,55,110},{95,75,20},{85,40,95},{20,85,95},{225,125,90} };   /* 18-24 dark, for backgrounds; 25 orange */

static struct {
  int cols, rows, x, y, top, bot, wrap;          /* wrap: the last column is full, the next letter goes to the next line */
  Cell pen;
  int sx, sy, sg; Cell spen;                     /* saved by ESC 7 */
  int ax, ay; Cell apen;                         /* the first screen, while the second one is shown */
  int alt, curs, appkeys, autowrap, insert, paste, origin, g0, g1, shift, mouse, sgr, focus, hold;
  u8 tabs[MAXC];
  int st, np, par[16], priv, inter; u32 uc; int un; int ol; char osc[128];
  Row *row[MAXR], *other[MAXR], *back[BACK]; int nback, hback;
  u8 d0[MAXR], d1[MAXR];                         /* per row: from - to that must be drawn; d0 > d1 = nothing */
  int ptop, pbot, pend;                          /* scrolling that the window still has to do: > 0 = up */
  char title[80]; int newtitle, bell;
  void (*reply)(const char *, int);
} V;

static void dirty(int y, int a, int b) { if (a < V.d0[y]) V.d0[y] = a; if (b > V.d1[y]) V.d1[y] = b; }
static void clean(int y) { V.d0[y] = 255; V.d1[y] = 0; }
static void alldirty(void) { int y; for (y = 0; y < V.rows; y++) dirty(y, 0, V.cols - 1); V.pend = 0; }
static Cell blank(void) { Cell c; c.ch = ' '; c.fg = FG; c.bg = V.pen.bg; c.at = 0; return c; }
static void wipe(int y, int a, int b) {
  Cell e = blank(), *c = V.row[y]->c; int x; if (a < 0) a = 0; if (b >= V.cols) b = V.cols - 1; if (a > b) return;
  for (x = a; x <= b; x++) c[x] = e; dirty(y, a, b);
}
static void scrollup(int top, int bot, int n) {
  int h = bot - top + 1, i, y; if (n < 1) return; if (n > h) n = h;
  for (i = 0; i < n; i++) {
    Row *r = V.row[top];
    if (!top && !V.alt) {                        /* the oldest one of the scroll back is used again */
      Row *o; if (V.nback < BACK && (o = malloc(sizeof(Row)))) V.back[(V.hback + V.nback++) % BACK] = r;
      else if (V.nback) { o = V.back[V.hback % BACK]; if (V.nback == BACK) { V.back[V.hback] = r; V.hback = (V.hback + 1) % BACK; } else { int k; for (k = 0; k < V.nback - 1; k++) V.back[(V.hback + k) % BACK] = V.back[(V.hback + k + 1) % BACK]; V.back[(V.hback + V.nback - 1) % BACK] = r; } }
      else o = r;
      r = o;
    }
    for (y = top; y < bot; y++) V.row[y] = V.row[y + 1];
    V.row[bot] = r;
    { Cell e = blank(); int x; for (x = 0; x < MAXC; x++) r->c[x] = e; }
  }
  if (V.pend && (V.ptop != top || V.pbot != bot || V.pend < 0)) { alldirty(); return; }
  V.ptop = top; V.pbot = bot; V.pend += n;
  for (y = top; y + n <= bot; y++) { V.d0[y] = V.d0[y + n]; V.d1[y] = V.d1[y + n]; }
  for (y = bot - n + 1; y <= bot; y++) { clean(y); dirty(y, 0, V.cols - 1); }
  if (V.pend >= h) { for (y = top; y <= bot; y++) dirty(y, 0, V.cols - 1); V.pend = 0; }
}
static void scrolldown(int top, int bot, int n) {
  int h = bot - top + 1, i, y; if (n < 1) return; if (n > h) n = h;
  for (i = 0; i < n; i++) { Row *r = V.row[bot]; for (y = bot; y > top; y--) V.row[y] = V.row[y - 1]; V.row[top] = r; { Cell e = blank(); int x; for (x = 0; x < MAXC; x++) r->c[x] = e; } }
  if (V.pend && (V.ptop != top || V.pbot != bot || V.pend > 0)) { alldirty(); return; }
  V.ptop = top; V.pbot = bot; V.pend -= n;
  for (y = bot; y - n >= top; y--) { V.d0[y] = V.d0[y - n]; V.d1[y] = V.d1[y - n]; }
  for (y = top; y < top + n; y++) { clean(y); dirty(y, 0, V.cols - 1); }
  if (-V.pend >= h) { for (y = top; y <= bot; y++) dirty(y, 0, V.cols - 1); V.pend = 0; }
}
static void down(void) { V.wrap = 0; if (V.y == V.bot) scrollup(V.top, V.bot, 1); else if (V.y < V.rows - 1) V.y++; }
static void go(int x, int y) { V.wrap = 0; V.x = x < 0 ? 0 : x >= V.cols ? V.cols - 1 : x; V.y = y < 0 ? 0 : y >= V.rows ? V.rows - 1 : y; }

static int width(u32 c) {
  if (c < 0x300) return 1;
  if (c < 0x370 || (c >= 0x200b && c <= 0x200f) || (c >= 0xfe00 && c <= 0xfe0f) || (c >= 0x20d0 && c <= 0x20ff) || c == 0x2060 || c == 0xfeff || (c >= 0xe0100 && c < 0xe01f0)) return 0;
  if (c < 0x1100) return 1;
  if (c <= 0x115f || (c >= 0x2e80 && c <= 0xa4cf && c != 0x303f) || (c >= 0xac00 && c <= 0xd7a3) || (c >= 0xf900 && c <= 0xfaff) || (c >= 0xfe30 && c <= 0xfe6f) || (c >= 0xff00 && c <= 0xff60) || (c >= 0xffe0 && c <= 0xffe6)) return 2;
  if ((c >= 0x1f300 && c <= 0x1f64f) || (c >= 0x1f680 && c <= 0x1f6ff) || (c >= 0x1f7e0 && c <= 0x1f7eb) || (c >= 0x1f900 && c <= 0x1faff) || (c >= 0x20000 && c <= 0x3fffd)) return 2;
  { static const u16 W[] = { 0x231a,0x231b,0x23e9,0x23ea,0x23eb,0x23ec,0x23f0,0x23f3,0x25fd,0x25fe,0x2614,0x2615,0x267f,0x2693,0x26a1,0x26aa,0x26ab,0x26bd,0x26be,0x26c4,0x26c5,0x26ce,0x26d4,0x26ea,0x26f2,0x26f3,0x26f5,0x26fa,0x26fd,0x2705,0x270a,0x270b,0x2728,0x274c,0x274e,0x2753,0x2754,0x2755,0x2757,0x2795,0x2796,0x2797,0x27b0,0x27bf,0x2b1b,0x2b1c,0x2b50,0x2b55 };
    unsigned i; if (c >= 0x231a && c <= 0x2b55) for (i = 0; i < sizeof W / 2; i++) if (W[i] == c) return 2; }
  return 1;
}
static void put(u32 c) {
  int w = width(c), x; Cell *r;
  if (V.shift ? V.g1 : V.g0) { static const u16 L[] = { 0x25c6,0x2592,0x2409,0x240c,0x240d,0x240a,0xb0,0xb1,0x2424,0x240b,0x2518,0x2510,0x250c,0x2514,0x253c,0x23ba,0x23bb,0x2500,0x23bc,0x23bd,0x251c,0x2524,0x2534,0x252c,0x2502,0x2264,0x2265,0x3c0,0x2260,0xa3,0xb7 }; if (c >= 0x60 && c <= 0x7e) c = L[c - 0x60]; }
  if (!w) return;
  if (c > 0xffff) c = c >= 0x1f534 && c <= 0x1f7eb ? 0x25cf : 0xfffd;
  if (V.wrap || (w == 2 && V.x == V.cols - 1 && V.autowrap)) { if (V.autowrap) { down(); V.x = 0; } V.wrap = 0; }
  r = V.row[V.y]->c;
  if (V.insert) { for (x = V.cols - 1; x >= V.x + w; x--) r[x] = r[x - w]; dirty(V.y, V.x, V.cols - 1); }
  if (!r[V.x].ch && V.x) { r[V.x - 1].ch = ' '; dirty(V.y, V.x - 1, V.x); }
  if (V.x + w < V.cols && !r[V.x + w].ch) { r[V.x + w].ch = ' '; dirty(V.y, V.x + w, V.x + w); }
  r[V.x] = V.pen; r[V.x].ch = c; dirty(V.y, V.x, V.x);
  if (w == 2 && V.x + 1 < V.cols) { r[V.x + 1] = V.pen; r[V.x + 1].ch = 0; dirty(V.y, V.x, V.x + 1); }
  if (V.x + w >= V.cols) { V.x = V.cols - 1; V.wrap = 1; } else V.x += w;
}

static int nearest(int r, int g, int b, int back) {        /* of the 16; colours keep their colour, greys stay grey */
  static u32 key[32]; static u8 val[32]; u32 k = (u32)(1 + back) << 24 | (u32)r << 16 | g << 8 | b; int h = (r * 5 + g * 3 + b + back) & 31, i, best = 0; long d = 0x7fffffff;
  int hi = r > g ? r : g, lo = r < g ? r : g; if (b > hi) hi = b; if (b < lo) lo = b;
  if (key[h] == k) return val[h];
  if (back && hi < 150) {                        /* dark ones: which kind of colour, not how bright */
    if (hi < 28) best = 0; else if (hi - lo < 24) best = 18; else for (i = 19; i < 25; i++) { int m = pal[i][0] > pal[i][1] ? pal[i][0] : pal[i][1]; long dr, dg, db, e; if (pal[i][2] > m) m = pal[i][2]; dr = r * 100L / hi - pal[i][0] * 100L / m; dg = g * 100L / hi - pal[i][1] * 100L / m; db = b * 100L / hi - pal[i][2] * 100L / m; e = dr * dr + dg * dg + db * db; if (e < d) { d = e; best = i; } }
    key[h] = k; val[h] = best; return best; }
  if (hi - lo < 24) best = hi < 28 ? 0 : hi < 80 ? 18 : hi < 160 ? 8 : hi < 228 ? 7 : 15;
  else for (i = 1; i < 26; i++) { long dr, dg, db, e; if (i == 7 || i == 8 || (i > 15 && i < 25)) continue; dr = r - pal[i][0]; dg = g - pal[i][1]; db = b - pal[i][2]; e = dr * dr * 3 + dg * dg * 4 + db * db * 2; if (i == 15) e *= 2; if (e < d) { d = e; best = i; } }
  
  key[h] = k; val[h] = best; return best;
}
static int col256(int n, int back) {
  static const u8 L[6] = { 0, 95, 135, 175, 215, 255 };
  if (n < 16) return n < 0 ? 0 : n; if (n > 255) return 7;
  if (n >= 232) { n = 8 + (n - 232) * 10; return nearest(n, n, n, back); }
  n -= 16; return nearest(L[n / 36], L[n / 6 % 6], L[n % 6], back);
}
static void sgr(void) {
  int i, n = V.np ? V.np : 1;
  for (i = 0; i < n; i++) { int p = V.par[i];
    if (!p) { V.pen.fg = FG; V.pen.bg = BG; V.pen.at = 0; }
    else if (p == 1) V.pen.at |= BOLD; else if (p == 2) V.pen.at |= DIM; else if (p == 4) V.pen.at |= UNDER; else if (p == 7) V.pen.at |= REV; else if (p == 8) V.pen.at |= HIDE;
    else if (p == 22) V.pen.at &= ~(BOLD | DIM); else if (p == 24) V.pen.at &= ~UNDER; else if (p == 27) V.pen.at &= ~REV; else if (p == 28) V.pen.at &= ~HIDE;
    else if (p >= 30 && p < 38) V.pen.fg = p - 30; else if (p == 39) V.pen.fg = FG; else if (p >= 40 && p < 48) V.pen.bg = p - 40; else if (p == 49) V.pen.bg = BG;
    else if (p >= 90 && p < 98) V.pen.fg = p - 82; else if (p >= 100 && p < 108) V.pen.bg = p - 92;
    else if (p == 38 || p == 48 || p == 58) { int c = -1;
      if (i + 2 < n && V.par[i + 1] == 5) { c = col256(V.par[i + 2], p == 48); i += 2; } else if (i + 4 < n && V.par[i + 1] == 2) { c = nearest(V.par[i + 2] & 255, V.par[i + 3] & 255, V.par[i + 4] & 255, p == 48); i += 4; } else break;
      if (p == 38) V.pen.fg = c; else if (p == 48) V.pen.bg = c ? c : BG; }
  }
}
static void swapscreen(int on) {
  int y; if (V.alt == on) return;
  for (y = 0; y < V.rows; y++) { Row *r = V.row[y]; V.row[y] = V.other[y]; V.other[y] = r; }
  V.alt = on; alldirty();
}
static void mode(int p, int on) {
  if (V.priv != '?') { if (p == 4) V.insert = on; return; }
  switch (p) {
    case 1: V.appkeys = on; break; case 6: V.origin = on; go(0, on ? V.top : 0); break; case 7: V.autowrap = on; break; case 25: V.curs = on; dirty(V.y, V.x, V.x); break;
    case 1000: case 1002: case 1003: V.mouse = on ? p : 0; break; case 1006: V.sgr = on; break; case 1004: V.focus = on; break; case 2004: V.paste = on; break;
    case 2026: V.hold = on; break;               /* a whole picture is coming: draw when it is complete */
    case 47: case 1047: swapscreen(on); break;
    case 1049: { int y; if (on && !V.alt) { V.ax = V.x; V.ay = V.y; V.apen = V.pen; swapscreen(1); for (y = 0; y < V.rows; y++) wipe(y, 0, V.cols - 1); } else if (!on && V.alt) { swapscreen(0); go(V.ax, V.ay); V.pen = V.apen; } } break;
  }
}
static void vtreset(void) {
  int i; V.x = V.y = V.wrap = V.top = 0; V.bot = V.rows - 1; V.pen.ch = ' '; V.pen.fg = FG; V.pen.bg = BG; V.pen.at = 0; V.spen = V.apen = V.pen; V.sx = V.sy = 0;
  V.curs = V.autowrap = 1; V.appkeys = V.insert = V.paste = V.origin = V.g0 = V.g1 = V.shift = V.mouse = V.sgr = V.focus = V.hold = V.st = V.un = 0;
  for (i = 0; i < MAXC; i++) V.tabs[i] = !(i & 7);
}
static void csi(int c) {
  int p = V.np ? V.par[0] : 0, n = p ? p : 1, i, q = V.np > 1 ? V.par[1] : 0; char b[48];
  if (V.inter) { if (V.inter == '$' && c == 'p' && V.priv == '?') { V.reply(b, sprintf(b, "\033[?%d;%d$y", p, p == 2026 ? (V.hold ? 1 : 2) : 0)); } else if (V.inter == '!' && c == 'p') vtreset(); return; }
  if (V.priv && c != 'h' && c != 'l') { if (V.priv == '>' && c == 'c') V.reply("\033[>0;10;1c", 10); else if (V.priv == '?' && (c == 'J' || c == 'K')) ; else return; }
  switch (c) {
    case 'A': i = V.y >= V.top ? V.top : 0; go(V.x, V.y - n < i ? i : V.y - n); break;
    case 'B': case 'e': i = V.y <= V.bot ? V.bot : V.rows - 1; go(V.x, V.y + n > i ? i : V.y + n); break;
    case 'C': case 'a': go(V.x + n, V.y); break; case 'D': go(V.x - n, V.y); break;
    case 'E': go(0, V.y + n); break; case 'F': go(0, V.y - n); break; case 'G': case '`': go(n - 1, V.y); break; case 'd': go(V.x, n - 1 + (V.origin ? V.top : 0)); break;
    case 'H': case 'f': go((q ? q : 1) - 1, n - 1 + (V.origin ? V.top : 0)); break;
    case 'I': while (n-- && V.x < V.cols - 1) do V.x++; while (V.x < V.cols - 1 && !V.tabs[V.x]); break; case 'Z': while (n-- && V.x) do V.x--; while (V.x && !V.tabs[V.x]); break;
    case 'J': if (p == 0) { wipe(V.y, V.x, V.cols - 1); for (i = V.y + 1; i < V.rows; i++) wipe(i, 0, V.cols - 1); } else if (p == 1) { wipe(V.y, 0, V.x); for (i = 0; i < V.y; i++) wipe(i, 0, V.cols - 1); } else if (p == 2) for (i = 0; i < V.rows; i++) wipe(i, 0, V.cols - 1); break;
    case 'K': wipe(V.y, p ? 0 : V.x, p == 1 ? V.x : V.cols - 1); break;
    case 'L': if (V.y >= V.top && V.y <= V.bot) scrolldown(V.y, V.bot, n); break;
    case 'M': if (V.y >= V.top && V.y <= V.bot) { if (V.y) scrollup(V.y, V.bot, n); else { int a = V.alt; V.alt = 1; scrollup(0, V.bot, n); V.alt = a; } } break;
    case 'S': scrollup(V.top, V.bot, n); break; case 'T': if (V.np < 2) scrolldown(V.top, V.bot, n); break;
    case 'P': { Cell *r = V.row[V.y]->c; if (n > V.cols - V.x) n = V.cols - V.x; for (i = V.x; i + n < V.cols; i++) r[i] = r[i + n]; dirty(V.y, V.x, V.cols - 1); wipe(V.y, V.cols - n, V.cols - 1); } break;
    case '@': { Cell *r = V.row[V.y]->c; if (n > V.cols - V.x) n = V.cols - V.x; for (i = V.cols - 1; i >= V.x + n; i--) r[i] = r[i - n]; dirty(V.y, V.x, V.cols - 1); wipe(V.y, V.x, V.x + n - 1); } break;
    case 'X': if (n > V.cols) n = V.cols; wipe(V.y, V.x, V.x + n - 1); break;
    case 'b': if (n > V.cols) n = V.cols; if (V.x && V.row[V.y]->c[V.x - 1].ch) { u32 k = V.row[V.y]->c[V.wrap ? V.x : V.x - 1].ch; while (n--) put(k); } break;
    case 'm': sgr(); break;
    case 'r': i = q && q <= V.rows ? q : V.rows; if (n < i) { V.top = n - 1; V.bot = i - 1; go(0, V.origin ? V.top : 0); } break;
    case 's': V.sx = V.x; V.sy = V.y; V.spen = V.pen; break; case 'u': go(V.sx, V.sy); V.pen = V.spen; break;
    case 'h': case 'l': for (i = 0; i < V.np; i++) mode(V.par[i], c == 'h'); break;
    case 'g': if (p == 3) memset(V.tabs, 0, MAXC); else if (!p) V.tabs[V.x] = 0; break;
    case 'n': if (p == 5) V.reply("\033[0n", 4); else if (p == 6) V.reply(b, sprintf(b, "\033[%d;%dR", V.y + 1 - (V.origin ? V.top : 0), V.x + 1)); break;
    case 'c': V.reply("\033[?62;22c", 9); break;
    case 't': if (p == 18) V.reply(b, sprintf(b, "\033[8;%d;%dt", V.rows, V.cols)); break;
  }
}
static void oscend(void) {
  V.osc[V.ol] = 0;
  if ((V.osc[0] == '0' || V.osc[0] == '2') && V.osc[1] == ';') { strncpy(V.title, V.osc + 2, 79); V.title[79] = 0; V.newtitle = 1; }
  else if (!strcmp(V.osc, "10;?")) V.reply("\033]10;rgb:ffff/ffff/ffff\033\\", 25); else if (!strcmp(V.osc, "11;?")) V.reply("\033]11;rgb:0000/0000/0000\033\\", 25);     /* white on black */
}
enum { GROUND, ESC, CSI, OSC, OSCE, STR, STRE, SET, SKIP };
static void vt(const u8 *s, long n) {
  while (n-- > 0) {
    int c = *s++;
    if (V.st == OSC) { if (c == 7) { oscend(); V.st = GROUND; } else if (c == 27) V.st = OSCE; else if (V.ol < 126) V.osc[V.ol++] = c; continue; }
    if (V.st == OSCE) { oscend(); V.st = GROUND; if (c == '\\') continue; V.st = ESC; }
    if (V.st == STR) { if (c == 27) V.st = STRE; else if (c == 7) V.st = GROUND; continue; }
    if (V.st == STRE) { V.st = c == '\\' ? GROUND : STR; continue; }
    if (c == 27) { V.st = ESC; V.un = 0; continue; }
    if (c < 32) { V.un = 0; switch (c) {
      case 7: V.bell = 1; break; case 8: if (V.x) V.x--; V.wrap = 0; break;
      case 9: V.wrap = 0; if (V.x < V.cols - 1) do V.x++; while (V.x < V.cols - 1 && !V.tabs[V.x]); break;
      case 10: case 11: case 12: down(); break; case 13: V.x = V.wrap = 0; break; case 14: V.shift = 1; break; case 15: V.shift = 0; break; case 24: case 26: V.st = GROUND; } continue; }
    switch (V.st) {
      case GROUND:
        if (c < 0x80) { if (V.un) { V.un = 0; put(0xfffd); } if (c != 127) put(c); }
        else if (c < 0xc0) { if (V.un) { V.uc = V.uc << 6 | (c & 63); if (!--V.un) put(V.uc); } else put(0xfffd); }
        else { if (V.un) put(0xfffd); if (c < 0xe0) { V.uc = c & 31; V.un = 1; } else if (c < 0xf0) { V.uc = c & 15; V.un = 2; } else if (c < 0xf8) { V.uc = c & 7; V.un = 3; } else { V.un = 0; put(0xfffd); } }
        break;
      case ESC: V.st = GROUND; switch (c) {
        case '[': V.st = CSI; V.np = V.priv = V.inter = 0; memset(V.par, 0, sizeof V.par); break; case ']': V.st = OSC; V.ol = 0; break; case 'P': case '_': case '^': case 'X': V.st = STR; break;
        case '(': case ')': V.st = SET; V.inter = c; break; case '*': case '+': case '#': case '%': case ' ': V.st = SKIP; break;
        case '7': V.sx = V.x; V.sy = V.y; V.spen = V.pen; V.sg = V.shift; break; case '8': go(V.sx, V.sy); V.pen = V.spen; V.shift = V.sg; break;
        case 'D': down(); break; case 'E': down(); V.x = 0; break; case 'M': V.wrap = 0; if (V.y == V.top) scrolldown(V.top, V.bot, 1); else if (V.y) V.y--; break;
        case 'H': V.tabs[V.x] = 1; break; case 'c': { int y; swapscreen(0); vtreset(); for (y = 0; y < V.rows; y++) wipe(y, 0, V.cols - 1); } break; } break;
      case SET: if (V.inter == '(') V.g0 = c == '0'; else V.g1 = c == '0'; V.st = GROUND; break;
      case SKIP: V.st = GROUND; break;
      case CSI:
        if (c >= '0' && c <= '9') { if (!V.np) V.np = 1; if (V.np <= 16 && V.par[V.np - 1] < 10000) V.par[V.np - 1] = V.par[V.np - 1] * 10 + c - '0'; }
        else if (c == ';' || c == ':') { if (!V.np) V.np = 1; V.np++; }
        else if (c >= '<' && c <= '?') V.priv = c; else if (c < '0') V.inter = c;
        else { if (V.np > 16) V.np = 16; V.st = GROUND; csi(c); } break;
    }
  }
}
/* A new size; the text stays as well as it can. 0 = no memory */
static int vtsize(int cols, int rows) {
  int y, i, first = !V.rows; if (cols > MAXC) cols = MAXC; if (rows > MAXR) rows = MAXR; if (cols < 10) cols = 10; if (rows < 3) rows = 3;
  if (first) { V.rows = rows; V.cols = cols; vtreset(); }
  for (y = 0; y < rows; y++) for (i = 0; i < 2; i++) { Row **r = i ? &V.other[y] : &V.row[y]; if (!*r) { int x; Cell e; e.ch = ' '; e.fg = FG; e.bg = BG; e.at = 0; if (!(*r = malloc(sizeof(Row)))) return 0; for (x = 0; x < MAXC; x++) (*r)->c[x] = e; } }
  if (!first && rows < V.rows && V.y >= rows) { int a = V.cols; V.top = 0; V.bot = V.rows - 1; scrollup(0, V.rows - 1, V.y - rows + 1); V.cols = a; V.y = rows - 1; }
  if (!first) for (y = V.rows; y < rows; y++) { V.rows = y + 1; V.cols = MAXC; wipe(y, 0, MAXC - 1); }
  V.rows = rows; V.cols = cols; V.top = 0; V.bot = rows - 1; V.wrap = 0; if (V.x >= cols) V.x = cols - 1; if (V.y >= rows) V.y = rows - 1; if (V.ay >= rows) V.ay = rows - 1; if (V.ax >= cols) V.ax = cols - 1;
  for (y = 0; y < MAXR; y++) clean(y); alldirty(); return 1;
}
