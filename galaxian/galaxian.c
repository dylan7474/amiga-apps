/* Galaxian for the Amiga 1200, in C.
   Based on our SDL2 game github.com/dylan7474/galaxian; new drawing, sound and
   controls. Full screen, 320 x 256, 50 pictures a second, Workbench 3.0 or later.

   How the picture is made (32 colours = 5 bitplanes):
     planes 0-2  aliens, ship, shots, text: moved by the blitter chip
     planes 3-4  stars: single dots, put there by the processor
   Two screens: we draw on the hidden one, then swap. */
#include <exec/types.h>
#include <exec/memory.h>
#include <devices/audio.h>
#include <resources/battclock.h>
#include <proto/battclock.h>
#include <dos/dos.h>
#include <graphics/gfxbase.h>
#include <graphics/modeid.h>
#include <intuition/intuition.h>
#include <intuition/screens.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <clib/alib_protos.h>
#include <stdarg.h>
#include <string.h>
#include "sprites.h"

static const char version[] __attribute__((used)) = "$VER: Galaxian 1.0 (25.12.2026)";

#define W 320
#define H 256
#define TOP 12                          /* the score line is above this */
#define BOTTOM 242                      /* the ships left are below this */
#define COLS 10
#define ROWS 6
#define CELLW 18
#define CELLH 14
#define FORMY 26                        /* top of the formation */
#define SHIPY 222
#define FP 64                           /* positions are in 1/64 of a dot */

enum { P_ALIEN = 0, P_FLIP = 8, P_SHIP = 16, P_MINI, P_BANG, P_SHOT = 22 };
enum { WHITE = 1, RED, YELLOW, CYAN, BLUE, PURPLE, ORANGE };
enum { DEAD, FORM, CURL, DIVE, BACK };
enum { TITLE, PLAY, DYING, CLEARED, OVER };

struct Alien { WORD state, x, y, x0, y0, vx, t, side, lead; };
static struct Alien al[ROWS][COLS];
static struct { WORD on, x, y; } shot[2], bomb[8];
static WORD bombvx[8];
static struct { WORD t, x, y; } bang[10];
static WORD shipx, formx, formdir, flap, flaptime, divetime, cooldown;
static WORD state, statetime, level = 1, lives, alive, demo, paused;
static LONG score, high, nextlife;
static BOOL need_save, hiscore_changed, running = TRUE, showspeed;
static ULONG frame;

/* ---- helpers --------------------------------------------------------------- */

static const UWORD putch[] = { 0x16c0, 0x4e75 };        /* move.b d0,(a3)+ ; rts */
static void format(char *out, const char *fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    RawDoFmt((STRPTR)fmt, (APTR)a, (void (*)())putch, out);
    va_end(a);
}
struct Library *BattClockBase;
static ULONG seed = 0x2468ace1;
static ULONG rnd(ULONG n)
{
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return (seed >> 8) % n;
}
static int iabs(int v) { return v < 0 ? -v : v; }

/* ---- sound: four channels of audio.device ----------------------------------- */

#define RATE 22050      /* at half this, the falling notes get false high notes on top */
#define NWAVES 3        /* one wave in 128, 64 and 32 steps: as fine as each note allows */
enum { S_SHOOT, S_HIT, S_DIVE, S_DIE, S_COUNT };
static struct MsgPort *aport;
static struct IOAudio *io[4], *ctl;
static BYTE *samples[S_COUNT], *waves, *nothing;
static const UWORD slen[S_COUNT] = { 4400, 5600, 17600, 22000 };
static BOOL sound_ok, busy[4];
static int hum;                                 /* steps in the wave now playing, 0 = silent */
static LONG chipclock;

static void quiet(int c)
{
    if (!busy[c]) return;
    if (!CheckIO((struct IORequest *)io[c])) AbortIO((struct IORequest *)io[c]);
    WaitIO((struct IORequest *)io[c]);
    busy[c] = FALSE;
}
static void start(int c, BYTE *data, int len, int period, int vol, int cycles)
{
    if (!sound_ok) return;
    quiet(c);
    io[c]->ioa_Request.io_Command = CMD_WRITE;
    io[c]->ioa_Request.io_Flags = ADIOF_PERVOL;
    io[c]->ioa_Data = (UBYTE *)data;
    io[c]->ioa_Length = len;
    io[c]->ioa_Period = period;
    io[c]->ioa_Volume = vol;
    io[c]->ioa_Cycles = cycles;
    BeginIO((struct IORequest *)io[c]);
    busy[c] = TRUE;
}
/* The chip holds the last level of a note that was cut off, which can be heard as a
   buzz, even after the program has ended.  So end with a moment of nothing. */
static void hush(int c)
{
    start(c, nothing, 32, 200, 0, 1);
}
static void sfx(int c, int s, int vol)
{
    if (!demo) start(c, samples[s], slen[s], chipclock / RATE, vol, 1);
}
static void control(int command, int flags)     /* for the note on channel 3 */
{
    ctl->ioa_Request.io_Unit = io[3]->ioa_Request.io_Unit;
    ctl->ioa_Request.io_Command = command;
    ctl->ioa_Request.io_Flags = flags | IOF_QUICK;
    BeginIO((struct IORequest *)ctl);
    WaitIO((struct IORequest *)ctl);
}
static void tone(int hz, int vol)               /* channel 3: a steady note */
{
    int steps = hz <= 220 ? 128 : hz <= 440 ? 64 : 32;
    if (!sound_ok) return;
    if (hum && (!vol || steps != hum)) {        /* stop where the wave is at zero: no click */
        control(ADCMD_FINISH, ADIOF_SYNCCYCLE);
        WaitIO((struct IORequest *)io[3]);
        busy[3] = FALSE; hum = 0;
        if (!vol) hush(3);
    }
    if (!vol) return;
    if (!hum) {                                 /* the waves lie one after the other: 128, 64, 32 */
        start(3, waves + 256 - 2 * steps, steps, chipclock / steps / hz, vol, 0);
        hum = steps; return;
    }
    ctl->ioa_Period = chipclock / steps / hz;
    ctl->ioa_Volume = vol;
    control(ADCMD_PERVOL, ADIOF_PERVOL);
}
/* A note that slides from f0 to f1 Hz while fading, with some hiss mixed in. */
static void slide(BYTE *b, int n, int f0, int f1, int wobble, int hiss)
{
    ULONG phase = 0, step = 0;
    int i, s, loud = 0, noise = 0, from = 0, to = 0;
    for (i = 0; i < n; i++) {
        if (!(i & 15)) {
            int f = f0 + (f1 - f0) * i / n + (wobble ? sine[(i >> 4) & 255] * wobble / 127 : 0);
            step = f * (0x1000000 / RATE);
            loud = (n - i) * 256 / n;
        }
        if (hiss) {                             /* a new random level every 4 steps, with a line between */
            if (!(i & 3)) { from = to; to = (int)rnd(256) - 128; }
            noise = from + (((to - from) * (i & 3)) >> 2);
        }
        s = sine[(phase >> 16) & 255] * (100 - hiss) + noise * hiss;
        s = (s / 100 * loud) >> 8;
        if (i < 64) s = s * i >> 6;             /* begin and end at zero: no click */
        if (n - i < 64) s = s * (n - i - 1) >> 6;
        b[i] = s;
        phase += step;
    }
}
static void sound_open(void)
{
    static UBYTE all[] = { 15 };
    int i, k;
    BYTE *w;
    aport = CreateMsgPort();
    ctl = AllocVec(sizeof *ctl, MEMF_PUBLIC | MEMF_CLEAR);
    waves = AllocVec(256, MEMF_CHIP);
    nothing = AllocVec(32, MEMF_CHIP | MEMF_CLEAR);
    if (!aport || !ctl || !waves || !nothing) return;
    for (i = 0; i < 4; i++) if (!(io[i] = AllocVec(sizeof *ctl, MEMF_PUBLIC | MEMF_CLEAR))) return;
    for (i = 0; i < S_COUNT; i++) if (!(samples[i] = AllocVec(slen[i], MEMF_CHIP))) return;
    for (w = waves, k = 0; k < NWAVES; k++)
        for (i = 0; i < 256; i += 2 << k) *w++ = (sine[i] * 3 + sine[(i * 2) & 255]) / 4;
    slide(samples[S_SHOOT], slen[S_SHOOT], 1700, 300, 0, 4);
    slide(samples[S_HIT], slen[S_HIT], 700, 120, 0, 40);
    slide(samples[S_DIVE], slen[S_DIVE], 1500, 400, 90, 0);
    slide(samples[S_DIE], slen[S_DIE], 300, 40, 0, 75);
    ctl->ioa_Request.io_Message.mn_ReplyPort = aport;
    ctl->ioa_Request.io_Message.mn_Length = sizeof *ctl;
    ctl->ioa_Request.io_Message.mn_Node.ln_Pri = 20;
    ctl->ioa_Data = all;
    ctl->ioa_Length = 1;
    if (OpenDevice((STRPTR)"audio.device", 0, (struct IORequest *)ctl, 0)) return;
    for (i = 0; i < 4; i++) { *io[i] = *ctl; io[i]->ioa_Request.io_Unit = (struct Unit *)(1L << i); }
    chipclock = (GfxBase->DisplayFlags & PAL) ? 3546895 : 3579545;
    sound_ok = TRUE;
}
static void sound_close(void)
{
    int i;
    if (sound_ok) {
        for (i = 0; i < 4; i++) hush(i);
        for (i = 0; i < 4; i++) { WaitIO((struct IORequest *)io[i]); busy[i] = FALSE; }
        CloseDevice((struct IORequest *)ctl);
    }
    for (i = 0; i < S_COUNT; i++) FreeVec(samples[i]);
    for (i = 0; i < 4; i++) FreeVec(io[i]);
    FreeVec(waves); FreeVec(nothing); FreeVec(ctl);
    if (aport) DeleteMsgPort(aport);
}

/* ---- drawing ------------------------------------------------------------------ */

#define STARS 56
#define STRIPW (COLS * CELLW + 8)
#define STRIPH (ROWS * CELLH)
static struct Screen *scr;
static struct Window *win;
static struct ScreenBuffer *sb[2];
static struct MsgPort *safeport;
static struct TextFont *font;
static struct BitMap *sheet, *strip[2];         /* pictures; the formation, wings up and down */
static UWORD *nopointer;
static struct Buf {
    struct RastPort rp;
    struct { WORD x, y, w, h; } old[48];        /* what to rub out next time */
    WORD n, wipe, hud;
    ULONG star[STARS];                          /* offsets of the dots + 1, 0 = none */
} buf[2];
static struct Buf *b;                           /* the hidden screen */
static int hidden = 1;
static struct { UWORD x, y; UBYTE colour, speed; } stars[STARS];

static void redraw(void) { buf[0].wipe = buf[1].wipe = 1; }
static void newhud(void) { buf[0].hud = buf[1].hud = 1; }

/* THEA1200 is an emulator with a very fast processor, but its blitter is slow, and so
   is sleeping until the next picture: both make it fall behind, and then the sound
   stutters.  So on a fast processor we draw and wait with the processor instead. */
static BOOL quick, awake;                        /* draw, and wait, with the processor */
#define VB (*(volatile ULONG *)&GfxBase->VBCounter)
static void next_picture(ULONG last)
{
    while (VB == last) if (!awake) WaitTOF();
}
/* Like BltBitMap for our first three planes: 0xc0 = copy, 0xe0 = add, 0x00 = wipe. */
static void blit(struct BitMap *from, int sx, int sy, struct BitMap *to, int x, int y, int w, int h,
                 int how, int planes, APTR unused)
{
    int p, i, k;
    if (!quick) { BltBitMap(from, sx, sy, to, x, y, w, h, how, planes, unused); return; }
    WaitBlit();                                 /* Text() may still be busy */
    for (p = 0; p < 3; p++) for (k = 0; k < h; k++) {
        UBYTE *s = from->Planes[p] + (sy + k) * from->BytesPerRow, *d = to->Planes[p] + (y + k) * to->BytesPerRow;
        if (!how && !((x | w) & 7)) { memset(d + (x >> 3), 0, w >> 3); continue; }
        for (i = 0; i < w; i += 16) {           /* 16 dots at a time */
            int a = sx + i, z = x + i;
            ULONG mask = w - i >= 16 ? 0xffff0000UL : ~0UL << (32 - (w - i));
            ULONG *o = (ULONG *)(d + (z >> 3)), v = 0;
            if (how) v = ((*(ULONG *)(s + (a >> 3)) << (a & 7)) & mask) >> (z & 7);
            if (how != 0xe0) *o = (*o & ~(mask >> (z & 7))) | v;
            else if (v) *o |= v;
        }
    }
}

/* Add a picture to the screen; anything outside the playing area is cut off. */
static void put(int pic, int sx, int x, int y, int w, int h)
{
    int sy = pic * 16;
    if (x < 0) { sx -= x; w += x; x = 0; }
    if (y < TOP) { sy += TOP - y; h -= TOP - y; y = TOP; }
    if (x + w > W) w = W - x;
    if (y + h > BOTTOM) h = BOTTOM - y;
    if (w <= 0 || h <= 0 || b->n >= 48) return;
    blit(sheet, sx, sy, b->rp.BitMap, x, y, w, h, 0xe0, 7, NULL);
    b->old[b->n].x = x; b->old[b->n].y = y; b->old[b->n].w = w; b->old[b->n].h = h;
    b->n++;
}

/* Keep the two pictures of the formation up to date: one alien at a time. */
static void cell(int r, int c)
{
    int f, type = r < 3 ? r : 3;
    for (f = 0; f < 2; f++)
        blit(sheet, 0, (P_ALIEN + type * 2 + (f ^ (c & 1))) * 16, strip[f],
                  4 + c * CELLW, r * CELLH, 16, 12, al[r][c].state == FORM ? 0xc0 : 0x00, 7, NULL);
}

static void text(int x, int y, int pen, const char *s)
{
    if (x < 0) x = (W - 8 * (int)strlen(s)) / 2;
    SetAPen(&b->rp, pen);
    Move(&b->rp, x, y + 6);
    Text(&b->rp, (STRPTR)s, strlen(s));
}

static void logo(void)
{
    static const char *letters[8] = {   /* G A L A X I A N, 5 x 7 */
        "01110100011000010111100011000101110", "01110100011000111111100011000110001",
        "10000100001000010000100001000011111", "01110100011000111111100011000110001",
        "10001100010101000100010101000110001", "11111001000010000100001000010011111",
        "01110100011000111111100011000110001", "10001110011010110011100011000110001" };
    static const UBYTE pen[7] = { YELLOW, YELLOW, ORANGE, ORANGE, RED, RED, PURPLE };
    int l, i;
    for (l = 0; l < 8; l++) for (i = 0; i < 35; i++) if (letters[l][i] == '1') {
        int x = 41 + l * 30 + (i % 5) * 5, y = 36 + (i / 5) * 5;
        SetAPen(&b->rp, pen[i / 5]);
        RectFill(&b->rp, x, y, x + 3, y + 3);
    }
}

static void draw_words(void)            /* only when something has changed */
{
    char s[60];
    int i;
    format(s, "SCORE %05ld   HIGH %05ld   LEVEL %2ld", score, high, (LONG)level);
    text(16, 1, WHITE, s);
    if (state == TITLE) {
        static const char *pts[4] = { "60   150-800", "50   100", "40   80", "30   60" };
        logo();
        text(-1, 88, CYAN, "IN LINE     DIVING");
        for (i = 0; i < 4; i++) {
            blit(sheet, 0, i * 32, b->rp.BitMap, 72, 104 + i * 18, 16, 12, 0xc0, 7, NULL);
            text(112, 106 + i * 18, WHITE, pts[i]);
        }
        text(-1, 188, YELLOW, "PRESS FIRE OR SPACE TO PLAY");
        text(-1, 206, WHITE, "Joystick or arrow keys");
        text(-1, 218, WHITE, "P = pause   Esc = leave");
        text(-1, 238, PURPLE, "Christmas Day 2026");
        return;
    }
    SetAPen(&b->rp, 0);
    RectFill(&b->rp, 0, BOTTOM, W - 1, H - 1);
    for (i = 0; i < lives - 1 && i < 8; i++)
        blit(sheet, 4, P_MINI * 16, b->rp.BitMap, 8 + i * 12, 245, 8, 7, 0xc0, 7, NULL);
    if (demo) text(-1, 247, YELLOW, "DEMO - PRESS FIRE TO PLAY");
    if (paused) text(-1, 160, YELLOW, "PAUSED");
    if (state == OVER) {
        text(-1, 150, RED, "GAME OVER");
        if (hiscore_changed) text(-1, 166, YELLOW, "NEW HIGH SCORE!");
    }
    if (state == CLEARED) { format(s, "LEVEL %ld", (LONG)level); text(-1, 150, CYAN, s); }
}

static void draw_stars(void)
{
    struct BitMap *bm = b->rp.BitMap;
    UBYTE *p3 = bm->Planes[3], *p4 = bm->Planes[4];
    ULONG o;
    int i;
    for (i = 0; i < STARS; i++) if ((o = b->star[i])) { p3[o - 1] = 0; p4[o - 1] = 0; }
    for (i = 0; i < STARS; i++) {
        UBYTE bit = 0x80 >> (stars[i].x & 7);
        b->star[i] = 0;
        if (((frame + i * 9) & 127) < 24) continue;             /* twinkle */
        o = (ULONG)(stars[i].y >> 4) * bm->BytesPerRow + (stars[i].x >> 3);
        if (stars[i].colour & 1) p3[o] |= bit;
        if (stars[i].colour & 2) p4[o] |= bit;
        b->star[i] = o + 1;
    }
}

static void draw(int speed)
{
    int r, c, i;
    b = &buf[hidden];
    if (b->wipe) {
        blit(b->rp.BitMap, 0, 0, b->rp.BitMap, 0, 0, W, H, 0x00, 7, NULL);
        b->wipe = 0; b->hud = 1; b->n = 0;
    }
    for (i = 0; i < b->n; i++)                                  /* rub out */
        blit(b->rp.BitMap, b->old[i].x, b->old[i].y, b->rp.BitMap, b->old[i].x, b->old[i].y,
                  b->old[i].w, b->old[i].h, 0x00, 7, NULL);
    b->n = 0;
    if (state != TITLE) {
        blit(strip[flap], 0, 0, b->rp.BitMap, formx - 4, FORMY, STRIPW, STRIPH, 0xc0, 7, NULL);
        for (r = 0; r < ROWS; r++) for (c = 0; c < COLS; c++) {
            struct Alien *a = &al[r][c];
            int pic = (r < 3 ? r : 3) * 2 + flap;
            if (a->state < CURL) continue;
            if (a->state == DIVE || (a->state == CURL && a->t > 20)) pic += P_FLIP;
            put(pic, 0, a->x / FP, a->y / FP, 16, 12);
        }
        for (i = 0; i < 2; i++) if (shot[i].on) put(P_SHOT, 0, shot[i].x, shot[i].y, 2, 6);
        for (i = 0; i < 8; i++) if (bomb[i].on) put(P_SHOT, 8, bomb[i].x / FP, bomb[i].y / FP, 2, 5);
        for (i = 0; i < 10; i++) if (bang[i].t) put(P_BANG + (24 - bang[i].t) / 6, 0, bang[i].x, bang[i].y, 16, 16);
        if (state == PLAY || state == CLEARED) put(P_SHIP, 0, shipx, SHIPY, 16, 16);
    }
    if (b->hud) { b->hud = 0; draw_words(); }
    if (showspeed) {
        char s[20];
        format(s, "%2ld/s ", (LONG)speed);
        text(276, 247, YELLOW, s);
    }
    draw_stars();
    WaitBlit();
    while (!ChangeScreenBuffer(scr, sb[hidden])) next_picture(VB);
    hidden ^= 1;
    while (!GetMsg(safeport)) if (!awake) WaitPort(safeport);               /* old screen now free */
}

/* ---- the game ------------------------------------------------------------------- */

static void explode(int x, int y)
{
    int i;
    for (i = 0; i < 9 && bang[i].t; i++) ;
    bang[i].t = 24; bang[i].x = x; bang[i].y = y;
}

static void new_level(void)
{
    int r, c;
    alive = 0;
    for (r = 0; r < ROWS; r++) for (c = 0; c < COLS; c++) {
        /* 2 flagships, 6 red, 8 purple, 30 blue, like the arcade */
        int here = r == 0 ? (c == 3 || c == 6) : r == 1 ? (c > 1 && c < 8) : r == 2 ? (c > 0 && c < 9) : 1;
        al[r][c].state = here ? FORM : DEAD;
        alive += here;
        cell(r, c);
    }
    formx = 70; formdir = 1; divetime = 100;
    memset(shot, 0, sizeof shot); memset(bomb, 0, sizeof bomb);
}

static void new_game(BOOL isdemo)
{
    demo = isdemo;
    score = 0; lives = 3; level = 1; nextlife = 5000;
    hiscore_changed = FALSE; paused = 0;
    memset(bang, 0, sizeof bang);
    shipx = W / 2 - 8;
    new_level();
    state = PLAY; statetime = 0;
    redraw();
}

static void go_title(void)
{
    state = TITLE; statetime = 0; demo = 0; paused = 0;
    tone(100, 0);
    redraw();
}

static void add_score(int n)
{
    score += n;
    if (!demo) {
        if (score >= nextlife) { lives++; nextlife += 10000; }
        if (score > high) { high = score; hiscore_changed = need_save = TRUE; }
    }
    newhud();
}

static void launch(int r, int c, int side, int lead)
{
    struct Alien *a = &al[r][c];
    a->state = CURL; a->t = 0; a->side = side; a->vx = 0; a->lead = lead;
    a->x0 = a->x = (formx + c * CELLW) * FP;
    a->y0 = a->y = (FORMY + r * CELLH) * FP;
    cell(r, c);
}

static void send_diver(void)
{
    int side = rnd(2) ? 1 : -1, r, c, i, n = 0;
    int row = rnd(4) == 0 ? 0 : 1 + rnd(ROWS - 1);              /* sometimes a flagship */
    for (i = 0; i < ROWS; i++) {
        r = (row + i) % ROWS;
        for (c = side > 0 ? COLS - 1 : 0; c >= 0 && c < COLS; c -= side) {      /* from the edge */
            if (al[r][c].state != FORM) continue;
            launch(r, c, side, 0);
            if (r == 0) {                                       /* bring two red friends */
                int k;
                for (k = c - 1; k <= c + 1 && n < 2; k++)
                    if (al[1][k].state == FORM) { launch(1, k, side, c + 1); n++; }
            }
            sfx(2, S_DIVE, 36);
            return;
        }
    }
}

static void kill_alien(int r, int c)
{
    static const UWORD in_line[4] = { 60, 50, 40, 30 }, diving[4] = { 150, 100, 80, 60 };
    struct Alien *a = &al[r][c];
    int type = r < 3 ? r : 3, pts, k, friends = 0;
    if (a->state == FORM) {
        pts = in_line[type];
        explode(formx + c * CELLW, FORMY + r * CELLH - 2);
    } else {
        pts = diving[type];
        if (r == 0) {
            for (k = 0; k < COLS; k++) if (al[1][k].state > FORM && al[1][k].lead == c + 1) friends++;
            if (friends == 1) pts = 200;
            if (friends == 2) pts = 300;
            if (!friends && level > 2) pts = 800;
        }
        explode(a->x / FP, a->y / FP - 2);
    }
    a->state = DEAD;
    cell(r, c);
    alive--;
    add_score(pts);
    sfx(1, S_HIT, 60);
}

static void ship_hit(void)
{
    explode(shipx - 6, SHIPY - 2); explode(shipx + 6, SHIPY + 2); explode(shipx, SHIPY - 6);
    sfx(1, S_DIE, 64); sfx(0, S_DIE, 64);
    lives--;
    state = DYING; statetime = 0;
    newhud();
}

static void move_alien(int r, int c)
{
    struct Alien *a = &al[r][c];
    int fast = level > 10 ? 10 : level, dx, i;
    switch (a->state) {
    case CURL:                          /* half a loop, up and over */
        a->t++;
        i = a->t * 128 / 40;
        a->x = a->x0 + a->side * (127 - sine[(i + 64) & 255]) * (12 * FP) / 127;
        a->y = a->y0 - sine[i & 255] * (12 * FP) / 127;
        if (a->t >= 40) { a->state = DIVE; a->t = 0; }
        break;
    case DIVE:
        a->t++;
        dx = shipx * FP - a->x;
        if (a->lead && al[0][a->lead - 1].state == DIVE) a->vx = al[0][a->lead - 1].vx;
        else if (a->y < 185 * FP) {     /* turn towards the ship, but not too sharply */
            a->vx += dx > 0 ? 3 : -3;
            if (a->vx > 80 + fast * 5) a->vx = 80 + fast * 5;
            if (a->vx < -80 - fast * 5) a->vx = -80 - fast * 5;
        }
        a->x += a->vx + sine[(a->t * 4) & 255] / 4;
        if (a->x < 2 * FP) { a->x = 2 * FP; a->vx = 40; }
        if (a->x > (W - 18) * FP) { a->x = (W - 18) * FP; a->vx = -40; }
        a->y += 76 + fast * 6;
        if (state == PLAY && a->y < 170 * FP && rnd(110) < (ULONG)(1 + fast))
            for (i = 0; i < (level < 3 ? 4 : 8); i++) if (!bomb[i].on) {
                bomb[i].on = 1; bomb[i].x = a->x + 7 * FP; bomb[i].y = a->y + 12 * FP;
                bombvx[i] = dx / 90;
                if (bombvx[i] > 50) bombvx[i] = 50;
                if (bombvx[i] < -50) bombvx[i] = -50;
                break;
            }
        if (a->y > BOTTOM * FP) {
            a->lead = 0;
            a->y = 0;
            if (alive <= 3 && state == PLAY) { a->t = 0; a->x = (20 + rnd(270)) * FP; }  /* no rest for the last few */
            else a->state = BACK;
        }
        break;
    case BACK:
        a->x = (formx + c * CELLW) * FP;
        a->y += 80;
        if (a->y >= (FORMY + r * CELLH) * FP) { a->state = FORM; cell(r, c); }
        break;
    }
}

static void update(int left, int right, int fire)
{
    int r, c, i, k;
    frame++;
    for (i = 0; i < STARS; i++) {
        stars[i].y += stars[i].speed;
        if (stars[i].y >= H * 16) { stars[i].y = 0; stars[i].x = rnd(W); }
    }
    statetime++;
    if (state == TITLE) {
        if (statetime > 600) new_game(TRUE);            /* 12 s, then show off */
        return;
    }
    if (++flaptime >= 25) { flaptime = 0; flap ^= 1; }
    if (frame & 1) {
        formx += formdir;
        if (formx > W - COLS * CELLW - 12 || formx < 14) formdir = -formdir;
    }
    for (i = 0; i < 10; i++) if (bang[i].t) bang[i].t--;

    if (state == PLAY) {
        if (left && shipx > 2) shipx -= 2;
        if (right && shipx < W - 18) shipx += 2;
        if (cooldown) cooldown--;
        if (fire && !cooldown) for (i = 0; i < 2; i++) if (!shot[i].on) {
            shot[i].on = 1; shot[i].x = shipx + 7; shot[i].y = SHIPY - 4;
            cooldown = 15;                              /* 0.3 s, as in our first version */
            sfx(0, S_SHOOT, 40);
            break;
        }
        if (--divetime <= 0) {
            send_diver();
            divetime = 100 - (level > 10 ? 10 : level) * 6 + rnd(30);
        }
    }
    for (i = 0; i < 2; i++) if (shot[i].on) {
        shot[i].y -= 5;
        if (shot[i].y < TOP) shot[i].on = 0;
    }
    for (i = 0; i < 8; i++) if (bomb[i].on) {
        bomb[i].y += 2 * FP + 10; bomb[i].x += bombvx[i];
        if (bomb[i].y > 238 * FP || bomb[i].x < 0 || bomb[i].x > (W - 2) * FP) { bomb[i].on = 0; continue; }
        if (state == PLAY && bomb[i].y / FP > SHIPY && iabs(bomb[i].x / FP - shipx - 7) < 7) {
            bomb[i].on = 0; ship_hit();
        }
    }
    for (r = 0; r < ROWS; r++) for (c = 0; c < COLS; c++) {
        struct Alien *a = &al[r][c];
        int x, y;
        if (a->state == DEAD) continue;
        if (a->state != FORM) move_alien(r, c);
        if (a->state == FORM) { x = formx + c * CELLW; y = FORMY + r * CELLH; }
        else { x = a->x / FP; y = a->y / FP; }
        for (k = 0; k < 2; k++)
            if (shot[k].on && shot[k].x > x && shot[k].x < x + 15 && shot[k].y < y + 11 && shot[k].y + 6 > y) {
                shot[k].on = 0; kill_alien(r, c); break;
            }
        if (a->state == DIVE && state == PLAY && iabs(x - shipx) < 12 && y > SHIPY - 9 && y < SHIPY + 13) {
            kill_alien(r, c); ship_hit();
        }
    }

    if (state == PLAY && !alive) { state = CLEARED; statetime = 0; level++; tone(100, 0); newhud(); }
    if (state == CLEARED && statetime == 110) { new_level(); state = PLAY; statetime = 0; redraw(); }
    if (state == DYING && statetime > 120) {
        if (lives > 0) { state = PLAY; shipx = W / 2 - 8; memset(bomb, 0, sizeof bomb); divetime = 80; }
        else if (demo) go_title();
        else { state = OVER; newhud(); }
        statetime = 0;
    }
    if (state == OVER && statetime > 400) go_title();

    /* background noise: a start-up tune, then a wobble that quickens as aliens go */
    if (!demo && (state == PLAY || state == DYING) && !(frame & 1)) {
        static const UWORD tune[8] = { 262, 330, 392, 523, 392, 523, 659, 784 };
        if (level == 1 && score == 0 && statetime < 64 && state == PLAY && lives == 3)
            tone(tune[statetime / 8], 30);
        else if (state == DYING) tone(100, 0);
        else {
            int step = 2 + (46 - alive) / 8;
            tone(120 + iabs((int)((frame * step) & 127) - 64), 14);
        }
    }
}

/* ---- demo player, keys and joystick --------------------------------------------- */

static void robot(int *left, int *right, int *fire)
{
    int r, c, i, want = shipx, best = 9999, danger = 0, mid = shipx + 8;
    for (r = 0; r < ROWS; r++) for (c = 0; c < COLS; c++) if (al[r][c].state) {
        int x = al[r][c].state == FORM ? formx + c * CELLW + formdir * 10 : (al[r][c].x + al[r][c].vx * 20) / FP;
        int d = iabs(x - shipx) - (al[r][c].state == DIVE ? 60 : 0);
        if (d < best) { best = d; want = x; }
    }
    for (i = 0; i < 8; i++) if (bomb[i].on && bomb[i].y > 150 * FP) {
        int x = bomb[i].x / FP;
        if (iabs(x - mid) < 14) danger = x < mid ? 1 : -1;
    }
    for (r = 0; r < ROWS; r++) for (c = 0; c < COLS; c++)
        if (al[r][c].state == DIVE && al[r][c].y > 175 * FP && iabs(al[r][c].x / FP - shipx) < 22)
            danger = al[r][c].x / FP < shipx ? 1 : -1;
    if (danger) { *right = danger > 0; *left = danger < 0; }
    else { *right = want > shipx + 2; *left = want < shipx - 2; }
    *fire = iabs(want - shipx) < 8 && (frame & 31) == 0;
}

static UBYTE keys[128];
/* The joystick port, read straight from the chips: any joystick or pad works. */
#define JOY1DAT (*(volatile UWORD *)0xdff00c)
#define CIAAPRA (*(volatile UBYTE *)0xbfe001)

static void load_high(void)
{
    BPTR f = Open((STRPTR)"PROGDIR:Galaxian.high", MODE_OLDFILE);
    if (!f) return;
    if (Read(f, &high, 4) != 4 || high < 0 || high > 99999999) high = 0;
    Close(f);
}
static void save_high(void)
{
    BPTR f = Open((STRPTR)"PROGDIR:Galaxian.high", MODE_NEWFILE);
    if (!f) return;
    Write(f, &high, 4);
    Close(f);
}

static BOOL open_screen(void)
{
    static ULONG colours[1 + 32 * 3 + 1];
    static const UBYTE rgb[8][3] = { {0,0,0}, {255,255,255}, {255,40,40}, {255,230,40}, {60,230,255},
                                     {70,100,255}, {210,80,255}, {255,150,30} };
    static const UBYTE star[4][3] = { {0,0,0}, {150,150,190}, {190,120,90}, {90,120,220} };
    static struct TextAttr topaz = { (STRPTR)"topaz.font", 8, 0, FPF_ROMFONT };
    ULONG mode = PAL_MONITOR_ID | LORES_KEY;
    int i, p, k;

    colours[0] = 32UL << 16;
    for (i = 0; i < 32; i++) for (k = 0; k < 3; k++)
        colours[1 + i * 3 + k] = ((i & 7) ? rgb[i & 7][k] : star[i >> 3][k]) * 0x1010101UL;
    if (ModeNotAvailable(mode)) mode = LORES_KEY;
    scr = OpenScreenTags(NULL, SA_DisplayID, mode, SA_Width, W, SA_Height, H, SA_Depth, 5,
                         SA_Colors32, (ULONG)colours, SA_Quiet, TRUE, SA_ShowTitle, FALSE,
                         SA_Type, CUSTOMSCREEN, SA_Title, (ULONG)"Galaxian", TAG_DONE);
    if (!scr) return FALSE;
    win = OpenWindowTags(NULL, WA_CustomScreen, (ULONG)scr, WA_Left, 0, WA_Top, 0, WA_Width, W, WA_Height, H,
                         WA_Backdrop, TRUE, WA_Borderless, TRUE, WA_Activate, TRUE, WA_RMBTrap, TRUE,
                         WA_NoCareRefresh, TRUE, WA_IDCMP, IDCMP_RAWKEY, TAG_DONE);
    font = OpenFont(&topaz);
    safeport = CreateMsgPort();
    nopointer = AllocVec(12, MEMF_CHIP | MEMF_CLEAR);
    if (!win || !font || !safeport || !nopointer) return FALSE;
    SetPointer(win, nopointer, 1, 16, 0, 0);

    sheet = AllocBitMap(16, PICTURES * 16, 3, BMF_CLEAR, NULL);
    strip[0] = AllocBitMap(STRIPW, STRIPH, 3, BMF_CLEAR, NULL);
    strip[1] = AllocBitMap(STRIPW, STRIPH, 3, BMF_CLEAR, NULL);
    if (!sheet || !strip[0] || !strip[1]) return FALSE;
    WaitBlit();
    for (i = 0; i < PICTURES; i++) for (p = 0; p < 3; p++) for (k = 0; k < 16; k++)
        *(UWORD *)(sheet->Planes[p] + (i * 16 + k) * sheet->BytesPerRow) = pictures[i][p][k];

    sb[0] = AllocScreenBuffer(scr, NULL, SB_SCREEN_BITMAP);
    sb[1] = AllocScreenBuffer(scr, NULL, 0);
    if (!sb[0] || !sb[1]) return FALSE;
    for (i = 0; i < 2; i++) {
        sb[i]->sb_DBufInfo->dbi_SafeMessage.mn_ReplyPort = safeport;
        InitRastPort(&buf[i].rp);
        buf[i].rp.BitMap = sb[i]->sb_BitMap;
        SetRast(&buf[i].rp, 0);
        buf[i].rp.Mask = 7;             /* never touch the stars */
        SetFont(&buf[i].rp, font);
        SetDrMd(&buf[i].rp, JAM2);
    }
    return TRUE;
}

static void close_screen(void)
{
    if (sb[0] && hidden == 0) { while (!ChangeScreenBuffer(scr, sb[0])) WaitTOF(); WaitTOF(); WaitTOF(); }
    WaitBlit();
    if (safeport) while (GetMsg(safeport)) ;
    if (sb[1]) FreeScreenBuffer(scr, sb[1]);
    if (sb[0]) FreeScreenBuffer(scr, sb[0]);
    if (sheet) FreeBitMap(sheet);
    if (strip[0]) FreeBitMap(strip[0]);
    if (strip[1]) FreeBitMap(strip[1]);
    if (win) { ClearPointer(win); CloseWindow(win); }
    if (scr) CloseScreen(scr);
    if (safeport) DeleteMsgPort(safeport);
    if (font) CloseFont(font);
    FreeVec(nopointer);
}

static void open_all_sound(void)                /* also finds out how fast the processor is */
{
    ULONG begin = VB;
    sound_open();
    quick = awake = sound_ok && VB - begin <= 6;        /* THEA1200 takes 1, a plain A1200 about 27 */
}

int main(void)
{
    struct DateStamp now;
    ULONG last, counted = 0, now2, ticks;
    int i, pictures_drawn = 0, speed = 50, firewas = 1, result = 20;

    if (GfxBase->LibNode.lib_Version < 39 || !open_screen()) {
        struct EasyStruct es = { sizeof es, 0, (STRPTR)"Galaxian",
            (STRPTR)"Galaxian needs Workbench 3.0 and\nabout 200 KB of graphics memory.", (STRPTR)"OK" };
        close_screen();
        EasyRequest(NULL, &es, NULL);
        return result;
    }
    open_all_sound();
    load_high();
    DateStamp(&now);
    seed ^= (now.ds_Minute << 12) + now.ds_Tick;
    for (i = 0; i < STARS; i++) {
        stars[i].x = rnd(W); stars[i].y = rnd(H * 16);
        stars[i].colour = 1 + rnd(3); stars[i].speed = 5 + rnd(3) * 4;
    }
    go_title();
    last = VB;
    BattClockBase = OpenResource((STRPTR)BATTCLOCKNAME);

    while (running) {
        struct IntuiMessage *msg;
        int left, right, fire, pressed;

        while ((msg = (struct IntuiMessage *)GetMsg(win->UserPort)) != NULL) {
            UWORD k = msg->Code, q = msg->Qualifier;
            ReplyMsg((struct Message *)msg);
            keys[k & 127] = !(k & 128);
            if ((k & 128) || (q & IEQUALIFIER_REPEAT)) continue;
            if (k == 0x45) { if (state == TITLE) running = FALSE; else go_title(); }    /* Esc */
            if (k == 0x19 && state == PLAY && !demo) { paused ^= 1; tone(100, 0); redraw(); }   /* P */
            if (k == 0x23) { showspeed ^= 1; redraw(); }                                /* F */
        }
        left = keys[0x4f] || keys[0x20] || (JOY1DAT & 0x200);
        right = keys[0x4e] || keys[0x22] || (JOY1DAT & 2);
        fire = keys[0x40] || keys[0x63] || !(CIAAPRA & 0x80);
        pressed = fire && !firewas;
        firewas = fire;
        if (pressed && (state == TITLE || demo)) { new_game(FALSE); cooldown = 15; }
        if (pressed && state == OVER && statetime > 50) go_title();
        if (demo) robot(&left, &right, &fire);

        /* If drawing took longer than 1/50 s, do more than one step to keep the game's speed. */
        next_picture(last);           /* never faster than 50 a second */
        ticks = VB - last;
        last += ticks;
        if (ticks > 4) ticks = 4;
        if (!paused) while (ticks--) update(left, right, fire);
        if (need_save && (state == OVER || state == TITLE)) { save_high(); need_save = FALSE; }
        draw(speed);
        pictures_drawn++;
        if (showspeed && BattClockBase && (now2 = ReadBattClock()) != counted) {   /* by the real clock */
            if (now2 - counted < 4) speed = pictures_drawn / (now2 - counted);
            counted = now2; pictures_drawn = 0;
        }
    }
    result = 0;
    if (need_save) save_high();
    sound_close();
    close_screen();
    return result;
}
