/* TestDrive: what can we do on the Amiga?  Menus, buttons, sound, speech and
   moving graphics in one Workbench window. Needs Workbench 3.1.
   No printf anywhere: that would open an extra text window. */
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/execbase.h>
#include <devices/audio.h>
#include <devices/narrator.h>
#include <devices/timer.h>
#include <dos/dos.h>
#include <graphics/gfxbase.h>
#include <intuition/intuition.h>
#include <libraries/gadtools.h>
#include <libraries/translator.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/gadtools.h>
#include <clib/alib_protos.h>
#include <stdarg.h>
#include <string.h>
#include "tables.h"

struct Library *TranslatorBase;         /* opened by hand: speech is optional */
#include <proto/translator.h>

static const char version[] __attribute__((used)) = "$VER: TestDrive 1.0 (25.12.2026)";

#define CW 384                          /* picture size (width a multiple of 16) */
#define CH 120
#define INW (CW + 16)
#define INH 192

enum { A_ABOUT = 1, A_INFO, A_QUIT, A_BEEP, A_STEREO, A_CHORD, A_DRUMS, A_TUNE,
       A_THUD, A_HUSH, A_HELLO, A_TIME, A_BALL, A_STARS, A_PLASMA, A_DRAW,
       A_SLOW, A_NORMAL, A_FAST, A_CLEAR, A_SAY, A_VOLUME };
enum { M_NONE, M_BALL, M_STARS, M_PLASMA, M_DRAW };

#define ID(x) ((APTR)(ULONG)(x))
static struct NewMenu newmenu[] = {
    { NM_TITLE, "Project" },
    {  NM_ITEM, "About...",            "A", 0, 0, ID(A_ABOUT) },
    {  NM_ITEM, "This Amiga...",       "I", 0, 0, ID(A_INFO) },
    {  NM_ITEM, NM_BARLABEL },
    {  NM_ITEM, "Quit",                "Q", 0, 0, ID(A_QUIT) },
    { NM_TITLE, "Sound" },
    {  NM_ITEM, "Beep",                "B", 0, 0, ID(A_BEEP) },
    {  NM_ITEM, "Left, then right",    "L", 0, 0, ID(A_STEREO) },
    {  NM_ITEM, "Chord",               "C", 0, 0, ID(A_CHORD) },
    {  NM_ITEM, "Drums",               "D", 0, 0, ID(A_DRUMS) },
    {  NM_ITEM, "Christmas tune",      "T", 0, 0, ID(A_TUNE) },
    {  NM_ITEM, NM_BARLABEL },
    {  NM_ITEM, "Ball makes a noise",  "N", CHECKIT | MENUTOGGLE | CHECKED, 0, ID(A_THUD) },
    {  NM_ITEM, "Stop sound",          "S", 0, 0, ID(A_HUSH) },
    { NM_TITLE, "Speech" },
    {  NM_ITEM, "Say hello",           "H", 0, 0, ID(A_HELLO) },
    {  NM_ITEM, "Say the time",        "M", 0, 0, ID(A_TIME) },
    { NM_TITLE, "Graphics" },
    {  NM_ITEM, "Bouncing ball",       "1", 0, 0, ID(A_BALL) },
    {  NM_ITEM, "Stars",               "2", 0, 0, ID(A_STARS) },
    {  NM_ITEM, "Plasma",              "3", 0, 0, ID(A_PLASMA) },
    {  NM_ITEM, "Draw with the mouse", "4", 0, 0, ID(A_DRAW) },
    {  NM_ITEM, NM_BARLABEL },
    {  NM_ITEM, "Speed" },
    {   NM_SUB, "Slow",                0, CHECKIT, 2 | 4, ID(A_SLOW) },
    {   NM_SUB, "Normal",              0, CHECKIT | CHECKED, 1 | 4, ID(A_NORMAL) },
    {   NM_SUB, "Fast",                0, CHECKIT, 1 | 2, ID(A_FAST) },
    {  NM_ITEM, "Clear",               "0", 0, 0, ID(A_CLEAR) },
    { NM_END }
};

static struct TextAttr topaz = { (STRPTR)"topaz.font", 8, 0, FPF_ROMFONT };
static struct Screen *screen;
static struct Window *win;
static struct Gadget *gads, *saygad;
static struct Menu *menu;
static struct TextFont *font;
static APTR vi;
static int cx, cy;                      /* top left of the picture */
static UBYTE canvas[CW * CH];           /* one byte (a colour number) per dot */
static LONG pens[20];                   /* 0-15 rainbow, then black white red grey */
static int npens;
#define BLACK ((UBYTE)pens[16])
#define WHITE ((UBYTE)pens[17])
#define RED   ((UBYTE)pens[18])
#define GREY  ((UBYTE)pens[19])
static int mode, speed = 2, volume = 48;
static BOOL running = TRUE, thud = TRUE;

/* ---- small helpers ------------------------------------------------------ */

static const UWORD putch[] = { 0x16c0, 0x4e75 };        /* move.b d0,(a3)+ ; rts */
static void format(char *out, const char *fmt, ...)     /* only %ld and %s */
{
    va_list args;
    va_start(args, fmt);
    RawDoFmt((STRPTR)fmt, (APTR)args, (void (*)())putch, out);
    va_end(args);
}

static ULONG seed = 0x1234567;
static ULONG rnd(ULONG n)
{
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return (seed >> 8) % n;
}

static void status(const char *s)
{
    struct RastPort *rp = win->RPort;
    int n = strlen(s), y = win->BorderTop + INH - 12;
    if (n > CW / 8) n = CW / 8;
    SetAPen(rp, 0);
    RectFill(rp, cx, y, cx + CW - 1, y + 8);
    SetAPen(rp, 1); SetBPen(rp, 0); SetDrMd(rp, JAM2);
    Move(rp, cx, y + 7);
    Text(rp, (STRPTR)s, n);
}

static void show(int x0, int y0, int x1, int y1)        /* picture -> window */
{
    x0 &= ~15; x1 |= 15;                /* steps of 16 dots suit the Amiga best */
    WriteChunkyPixels(win->RPort, cx + x0, cy + y0, cx + x1, cy + y1,
                      canvas + y0 * CW + x0, CW);
}
static void showall(void) { show(0, 0, CW - 1, CH - 1); }

static LONG ask(const char *body, const char *buttons)
{
    struct EasyStruct es = { sizeof es, 0, (STRPTR)"TestDrive", (STRPTR)body, (STRPTR)buttons };
    return EasyRequestArgs(win, &es, NULL, NULL);
}

/* ---- sound: we work out the waves, audio.device plays them --------------- */

#define MAXLEN 131070                   /* the most one channel can play in one go */
static struct MsgPort *aport;
static struct IOAudio *ioL, *ioR, *ioC; /* left, right, control */
static BYTE *bufL, *bufR;
static ULONG buflen, rate;
static BOOL playing;
static UBYTE pairs[] = { 3, 5, 10, 12 };        /* one left + one right channel */

static void sound_end(BOOL abort)
{
    if (!playing) return;
    if (abort) {
        if (!CheckIO((struct IORequest *)ioL)) AbortIO((struct IORequest *)ioL);
        if (!CheckIO((struct IORequest *)ioR)) AbortIO((struct IORequest *)ioR);
    }
    WaitIO((struct IORequest *)ioL);
    WaitIO((struct IORequest *)ioR);
    CloseDevice((struct IORequest *)ioC);       /* also gives the channels back */
    FreeVec(bufL); FreeVec(bufR);
    bufL = bufR = NULL;
    playing = FALSE;
}

/* Get room for a sound this many 1/1000 s long; halve the quality if short of memory. */
static BOOL sound_new(ULONG ms)
{
    sound_end(TRUE);
    for (rate = 11025; rate >= 5500; rate /= 2) {
        buflen = (rate * (ms / 10) / 100) & ~1UL;
        if (buflen > MAXLEN) buflen = MAXLEN;
        bufL = AllocVec(buflen, MEMF_CHIP | MEMF_CLEAR);
        bufR = AllocVec(buflen, MEMF_CHIP | MEMF_CLEAR);
        if (bufL && bufR) return TRUE;
        FreeVec(bufL); FreeVec(bufR);
        bufL = bufR = NULL;
    }
    status("Not enough graphics memory for that sound");
    return FALSE;
}

static void mix(BYTE *p, int v)
{
    v += *p;
    *p = v > 127 ? 127 : v < -128 ? -128 : v;
}

/* Notes are numbered as on a MIDI keyboard: 60 = middle C. Fades like a bell. */
static void note(BYTE *buf, ULONG start_ms, ULONG ms, int key, int loud)
{
    static const UWORD top[12] = {      /* Hz x 4, for keys 96 to 107 */
        8372, 8870, 9397, 9956, 10548, 11175, 11840, 12544, 13290, 14080, 14917, 15804 };
    ULONG i = rate * (start_ms / 10) / 100, n = rate * (ms / 10) / 100, k, phase = 0;
    ULONG step = top[key % 12] * ((1UL << 30) / rate / 4) >> (8 - key / 12);
    step *= 4;                          /* 2^32 = one full wave */
    if (i >= buflen) return;
    if (i + n > buflen) n = buflen - i;
    for (k = 0; k < n; k++, phase += step) {
        int env = loud * (int)(n - k) / (int)n;
        int s = sine[phase >> 24] * 3 + sine[(phase >> 23) & 255];     /* + one octave up */
        if (k < 32) env = env * (int)k / 32;                           /* no click */
        mix(buf + i + k, s * env >> 9);
    }
}

static void drum(BYTE *buf, ULONG start_ms, ULONG ms, BOOL kick, int loud)
{
    ULONG i = rate * (start_ms / 10) / 100, n = rate * (ms / 10) / 100, k, phase = 0;
    if (i >= buflen) return;
    if (i + n > buflen) n = buflen - i;
    for (k = 0; k < n; k++) {
        int left = n - k, env = loud * left / (int)n * left / (int)n, s;
        if (kick) {                     /* a low note that falls */
            phase += (45 + 110 * left / n) * (0x1000000 / rate);
            s = sine[(phase >> 16) & 255];
        } else s = (int)rnd(256) - 128; /* hiss */
        mix(buf + i + k, s * env >> 7);
    }
}

static BOOL sound_play(void)
{
    ULONG clock = (GfxBase->DisplayFlags & PAL) ? 3546895 : 3579545, units;
    struct IOAudio *io;
    int i;

    memset(ioL, 0, sizeof *ioL);
    ioL->ioa_Request.io_Message.mn_ReplyPort = aport;
    ioL->ioa_Request.io_Message.mn_Length = sizeof *ioL;
    ioL->ioa_Request.io_Message.mn_Node.ln_Pri = 10;
    ioL->ioa_Data = pairs;
    ioL->ioa_Length = sizeof pairs;
    if (OpenDevice((STRPTR)"audio.device", 0, (struct IORequest *)ioL, 0)) {
        FreeVec(bufL); FreeVec(bufR);
        bufL = bufR = NULL;
        status("All the sound channels are busy");
        return FALSE;
    }
    *ioR = *ioL; *ioC = *ioL;
    units = (ULONG)ioL->ioa_Request.io_Unit;

    ioC->ioa_Request.io_Command = CMD_STOP;     /* hold both, so they start together */
    DoIO((struct IORequest *)ioC);
    for (i = 0; i < 2; i++) {
        io = i ? ioR : ioL;
        io->ioa_Request.io_Unit = (struct Unit *)(units & (i ? 6 : 9));
        io->ioa_Request.io_Command = CMD_WRITE;
        io->ioa_Request.io_Flags = ADIOF_PERVOL;
        io->ioa_Data = (UBYTE *)(i ? bufR : bufL);
        io->ioa_Length = buflen;
        io->ioa_Period = clock / rate;
        io->ioa_Volume = volume;
        io->ioa_Cycles = 1;
        BeginIO((struct IORequest *)io);
    }
    ioC->ioa_Request.io_Command = CMD_START;
    DoIO((struct IORequest *)ioC);
    playing = TRUE;
    return TRUE;
}

static void set_volume(int v)
{
    volume = v;
    if (!playing) return;
    ioC->ioa_Request.io_Command = ADCMD_PERVOL;
    ioC->ioa_Request.io_Flags = ADIOF_PERVOL | IOF_QUICK;
    ioC->ioa_Period = ioL->ioa_Period;
    ioC->ioa_Volume = v;
    BeginIO((struct IORequest *)ioC);
    WaitIO((struct IORequest *)ioC);
}

static void play_beep(void)
{
    if (!sound_new(400)) return;
    note(bufL, 0, 400, 81, 90); note(bufR, 0, 400, 81, 90);
    if (sound_play()) status("Beep");
}
static void play_stereo(void)
{
    if (!sound_new(1600)) return;
    note(bufL, 0, 700, 69, 100); note(bufR, 800, 700, 76, 100);
    if (sound_play()) status("Low note on the left, then a high note on the right");
}
static void play_chord(void)
{
    static const UBYTE k[] = { 48, 55, 60, 64, 67, 72 };
    int i;
    if (!sound_new(3000)) return;
    for (i = 0; i < 6; i++) note((i & 1) ? bufR : bufL, i * 150, 3000 - i * 150, k[i], 45);
    if (sound_play()) status("C major, six notes on two channels");
}
static void play_drums(void)
{
    int i;
    if (!sound_new(4000)) return;
    for (i = 0; i < 16; i++) {
        ULONG t = i * 240;
        if (i % 4 == 0 || i % 8 == 5) { drum(bufL, t, 240, TRUE, 110); drum(bufR, t, 240, TRUE, 110); }
        if (i % 4 == 2) { drum(bufL, t, 200, FALSE, 50); drum(bufR, t, 200, FALSE, 50); }
        drum(bufR, t, 50, FALSE, 25);
    }
    if (sound_play()) status("Drums, made from a falling note and hiss");
}
static void play_tune(void)             /* Jingle Bells (1857), so free to use */
{
    static const UBYTE tune[][2] = {    /* key, beats */
        {76,1},{76,1},{76,2}, {76,1},{76,1},{76,2}, {76,1},{79,1},{72,1},{74,1}, {76,4},
        {77,1},{77,1},{77,1},{77,1}, {77,1},{76,1},{76,2}, {79,1},{79,1},{77,1},{74,1}, {72,4} };
    static const UBYTE bass[] = { 48, 48, 48, 48, 53, 48, 55, 48 };
    ULONG t = 0;
    int i;
    status("Working out the tune...");
    if (!sound_new(9800)) return;
    for (i = 0; i < (int)(sizeof tune / 2); i++) {
        note(bufL, t, tune[i][1] * 300, tune[i][0], 100);
        note(bufR, t, tune[i][1] * 300, tune[i][0], 35);
        t += tune[i][1] * 300;
    }
    for (i = 0; i < 16; i++) {
        int b = bass[i / 2];
        note(bufR, i * 600, 300, b, 70);
        note(bufR, i * 600 + 300, 280, b + 12, 30);
        note(bufR, i * 600 + 300, 280, b + 16, 30);
        note(bufR, i * 600 + 300, 280, b + 19, 30);
    }
    if (sound_play()) status("Tune on the left, piano part on the right");
}

/* ---- speech: English -> sounds -> voice ---------------------------------- */

static struct MsgPort *vport;
static struct narrator_rb *voice;
static BOOL speaking;
static UBYTE phonemes[1024];

static void speech_end(BOOL abort)
{
    if (!speaking) return;
    if (abort && !CheckIO((struct IORequest *)voice)) AbortIO((struct IORequest *)voice);
    WaitIO((struct IORequest *)voice);
    CloseDevice((struct IORequest *)voice);
    speaking = FALSE;
}

static void say(const char *s)
{
    char msg[60];
    speech_end(TRUE);
    if (!s[0]) return;
    if (!TranslatorBase) TranslatorBase = OpenLibrary((STRPTR)"translator.library", 0);
    if (!TranslatorBase) { status("No speech: translator.library is missing"); return; }
    memset(voice, 0, sizeof *voice);
    voice->message.io_Message.mn_ReplyPort = vport;
    voice->message.io_Message.mn_Length = sizeof *voice;
    if (OpenDevice((STRPTR)"narrator.device", 0, (struct IORequest *)voice, 0)) {
        status("No speech: narrator.device is missing");
        return;
    }
    memset(phonemes, 0, sizeof phonemes);
    Translate((STRPTR)s, strlen(s), (STRPTR)phonemes, sizeof phonemes - 2);
    voice->ch_masks = pairs;
    voice->nm_masks = sizeof pairs;
    voice->volume = 64;
    voice->message.io_Command = CMD_WRITE;
    voice->message.io_Data = phonemes;
    voice->message.io_Length = strlen((char *)phonemes);
    SendIO((struct IORequest *)voice);
    speaking = TRUE;
    format(msg, "Saying: %s", (ULONG)"");
    strncat(msg, s, 38);
    status(msg);
}

static void say_time(void)
{
    struct DateStamp d;
    char s[60];
    LONG h, m;
    DateStamp(&d);
    h = d.ds_Minute / 60; m = d.ds_Minute % 60;
    if (h > 12) h -= 12;
    if (!h) h = 12;
    if (m == 0)      format(s, "It is %ld o'clock.", h);
    else if (m < 10) format(s, "It is %ld oh %ld.", h, m);
    else             format(s, "It is %ld %ld.", h, m);
    say(s);
}

/* ---- moving pictures ------------------------------------------------------ */

#define R 44
static UBYTE balllon[2 * R][2 * R], balllat[2 * R], ballgap[2 * R];     /* gap = empty dots each side */
static LONG bx, by, vx, vy;
static UBYTE spin;
static struct { WORD x, y, z; } star[160];
static UWORD tick;

static LONG root(LONG n) { LONG r = 0; while ((r + 1) * (r + 1) <= n) r++; return r; }
static int asn(LONG v) { return v < 0 ? -arcsin[-v] : arcsin[v]; }

static void ball_setup(void)            /* wrap a chequered map round a ball, once */
{
    int x, y;
    for (y = 0; y < 2 * R; y++) {
        LONG dy = 2 * y - (2 * R - 1), w = root((2 * R) * (2 * R) - dy * dy);
        balllat[y] = 64 + asn(dy * 128 / (2 * R));
        for (x = 0; x < 2 * R; x++) {
            LONG dx = 2 * x - (2 * R - 1);
            if (dx > w || dx < -w) { if (x < R) ballgap[y] = x + 1; }
            else balllon[y][x] = 64 + asn(dx * 128 / w);
        }
    }
}

static void bounce_sound(void)
{
    if (!thud || playing || speaking || !sound_new(200)) return;
    drum(bufL, 0, 200, TRUE, 100); drum(bufR, 0, 200, TRUE, 100);
    sound_play();
}

static void grid(int x0, int y0, int x1, int y1)        /* background, this part only */
{
    int x, y;
    for (y = y0; y <= y1; y++) {
        UBYTE *p = canvas + y * CW;
        if (y % 17 == 0) memset(p + x0, pens[12], x1 - x0 + 1);
        else {
            memset(p + x0, GREY, x1 - x0 + 1);
            for (x = x0 + ((7 - x0) & 15); x <= x1; x += 16) p[x] = pens[12];
        }
    }
}

static void draw_ball(void)
{
    static UBYTE shade[2][129];
    BOOL hit = FALSE;
    int x, y, px, py, x0 = bx / 64, y0 = by / 64, x1, y1;
    bx += vx * speed / 2; by += vy * speed / 2; vy += 12 * speed / 2;
    if (bx < 0) { bx = 0; vx = -vx; hit = TRUE; }
    if (bx > (CW - 2 * R) * 64) { bx = (CW - 2 * R) * 64; vx = -vx; hit = TRUE; }
    if (by > (CH - 2 * R) * 64) { by = (CH - 2 * R) * 64; vy = -210; hit = TRUE; }
    if (by < 0) { by = 0; vy = 0; }
    spin += vx > 0 ? -speed : speed;
    px = bx / 64; py = by / 64;
    x1 = (px > x0 ? px : x0) + 2 * R - 1; y1 = (py > y0 ? py : y0) + 2 * R - 1;
    if (px < x0) x0 = px;
    if (py < y0) y0 = py;
    grid(x0, y0, x1, y1);               /* redraw only where the ball was and is: faster */
    for (x = 0; x <= 128; x++) {        /* the colours along one line of the ball */
        BOOL odd = ((UBYTE)(x + spin) >> 4) & 1;
        shade[0][x] = odd ? RED : WHITE;
        shade[1][x] = odd ? WHITE : RED;
    }
    for (y = 0; y < 2 * R; y++) {
        int gap = ballgap[y], n = 2 * R - 2 * gap;
        UBYTE *p = canvas + (py + y) * CW + px + gap, *lon = &balllon[y][gap];
        const UBYTE *colour = shade[(balllat[y] >> 4) & 1];
        while (n-- > 0) *p++ = colour[*lon++];
    }
    show(x0, y0, x1, y1);
    if (hit) bounce_sound();
}

static void new_star(int i) { star[i].x = (WORD)rnd(800) - 400; star[i].y = (WORD)rnd(400) - 200; star[i].z = 255; }

static void draw_stars(void)
{
    int i, x, y;
    memset(canvas, BLACK, sizeof canvas);
    for (i = 0; i < 160; i++) {
        star[i].z -= speed;
        if (star[i].z < 8) new_star(i);
        x = CW / 2 + star[i].x * 64 / star[i].z;
        y = CH / 2 + star[i].y * 64 / star[i].z;
        if (x < 0 || x >= CW - 1 || y < 0 || y >= CH - 1) { new_star(i); continue; }
        canvas[y * CW + x] = star[i].z > 160 ? GREY : WHITE;
        if (star[i].z < 80) canvas[y * CW + x + 1] = canvas[(y + 1) * CW + x] = canvas[(y + 1) * CW + x + 1] = WHITE;
    }
    showall();
}

static void draw_plasma(void)
{
    static WORD col[CW];
    static UBYTE map[1024];
    int x, y, i;
    tick += speed;
    for (i = 0; i < 1024; i++) map[i] = pens[(i >> 4) & 15];
    for (x = 0; x < CW; x += 2) col[x] = sine[(x + tick) & 255] + sine[(x / 2 - tick * 2) & 255] + 512;
    for (y = 0; y < CH; y += 2) {       /* blocks of 2 x 2 dots: four times less work */
        UBYTE *p = canvas + y * CW;
        int row = sine[(y * 2 + tick) & 255], d = y + tick;
        for (x = 0; x < CW; x += 2) {
            UBYTE c = map[(col[x] + row + sine[(x + d) & 255]) & 1023];
            *p++ = c; *p++ = c;
        }
        memcpy(p, p - CW, CW);
    }
    showall();
}

static int lastx, lasty;
static BOOL drawing;
static void dot(int x, int y)
{
    if (x < 1 || y < 1 || x > CW - 2 || y > CH - 2) return;
    memset(canvas + (y - 1) * CW + x - 1, pens[tick & 15], 3);
    memset(canvas + y * CW + x - 1, pens[tick & 15], 3);
    memset(canvas + (y + 1) * CW + x - 1, pens[tick & 15], 3);
}
static void draw_to(int x, int y)
{
    int dx = x - lastx, dy = y - lasty, i, x0, y0, x1, y1;
    int n = dx < 0 ? -dx : dx, m = dy < 0 ? -dy : dy;
    if (m > n) n = m;
    if (!n) n = 1;
    for (i = 0; i <= n; i++) dot(lastx + dx * i / n, lasty + dy * i / n);
    x0 = (x < lastx ? x : lastx) - 1; x1 = (x > lastx ? x : lastx) + 1;
    y0 = (y < lasty ? y : lasty) - 1; y1 = (y > lasty ? y : lasty) + 1;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > CW - 1) x1 = CW - 1;
    if (y1 > CH - 1) y1 = CH - 1;
    if (x0 <= x1 && y0 <= y1) show(x0, y0, x1, y1);
    lastx = x; lasty = y; tick++;
}

static void set_mode(int m)
{
    int i;
    mode = m;
    drawing = FALSE;
    memset(canvas, m == M_DRAW ? WHITE : BLACK, sizeof canvas);
    if (m == M_BALL) { bx = 64 * 20; by = 0; vx = 130; vy = 0; grid(0, 0, CW - 1, CH - 1); }
    if (m == M_STARS) for (i = 0; i < 160; i++) { new_star(i); star[i].z = 8 + rnd(247); }
    showall();
    status(m == M_BALL ? "Bouncing ball" : m == M_STARS ? "Stars" : m == M_PLASMA ? "Plasma"
         : m == M_DRAW ? "Hold the left button and draw" : "Ready");
}

/* ---- about, information, menu choices ------------------------------------- */

static void info(void)
{
    char s[500];
    UWORD f = SysBase->AttnFlags;
    const char *cpu = (f & AFF_68040) ? "68040 or better" : (f & AFF_68030) ? "68030"
                    : (f & AFF_68020) ? "68020" : "68000";
    format(s, "Kickstart %ld.%ld\nProcessor %s, maths chip: %s\n"
              "Graphics memory free: %ld KB\nOther memory free: %ld KB\n"
              "Screen %ld x %ld, %ld bits of colour\nPicture chips: %s",
           (ULONG)SysBase->LibNode.lib_Version, (ULONG)SysBase->SoftVer,
           (ULONG)cpu, (ULONG)((f & (AFF_68881 | AFF_68882 | AFF_FPU40)) ? "yes" : "no"),
           AvailMem(MEMF_CHIP) >> 10, AvailMem(MEMF_FAST) >> 10,
           (ULONG)screen->Width, (ULONG)screen->Height,
           GetBitMapAttr(screen->RastPort.BitMap, BMA_DEPTH),
           (ULONG)((GfxBase->ChipRevBits0 & GFXF_AA_ALICE) ? "AGA (A1200)" : "older than AGA"));
    ask(s, "OK");
}

static void action(ULONG id, struct MenuItem *item)
{
    switch (id) {
    case A_ABOUT:
        ask("TestDrive 1.0\nMenus, sound, speech and graphics\n\n"
            "Written in C on Christmas Day 2026", "OK");
        break;
    case A_INFO:   info(); break;
    case A_QUIT:   if (ask("Leave TestDrive?", "Quit|Stay")) running = FALSE; break;
    case A_BEEP:   play_beep(); break;
    case A_STEREO: play_stereo(); break;
    case A_CHORD:  play_chord(); break;
    case A_DRUMS:  play_drums(); break;
    case A_TUNE:   play_tune(); break;
    case A_THUD:   thud = item && (item->Flags & CHECKED); break;
    case A_HUSH:   sound_end(TRUE); speech_end(TRUE); status("Quiet"); break;
    case A_HELLO:  say("Hello. I am your Amiga. Happy Christmas!"); break;
    case A_TIME:   say_time(); break;
    case A_SAY:    say((char *)((struct StringInfo *)saygad->SpecialInfo)->Buffer); break;
    case A_BALL:   set_mode(M_BALL); break;
    case A_STARS:  set_mode(M_STARS); break;
    case A_PLASMA: set_mode(M_PLASMA); break;
    case A_DRAW:   set_mode(M_DRAW); break;
    case A_CLEAR:  set_mode(mode == M_DRAW ? M_DRAW : M_NONE); break;
    case A_SLOW:   speed = 1; break;
    case A_NORMAL: speed = 2; break;
    case A_FAST:   speed = 4; break;
    }
}

/* ---- set up, wait for things to happen, tidy up --------------------------- */

static BOOL make_gadgets(void)
{
    static const struct { const char *text; UWORD id; } b[] = {
        { "Ball", A_BALL }, { "Stars", A_STARS }, { "Plasma", A_PLASMA },
        { "Tune", A_TUNE }, { "Drums", A_DRUMS }, { "Quiet", A_HUSH } };
    struct Gadget *g = CreateContext(&gads);
    struct NewGadget ng;
    int i, left = screen->WBorLeft + 8, top = screen->WBorTop + screen->Font->ta_YSize + 1;

    memset(&ng, 0, sizeof ng);
    ng.ng_VisualInfo = vi; ng.ng_TextAttr = &topaz;
    ng.ng_TopEdge = top + CH + 12; ng.ng_Width = 60; ng.ng_Height = 14; ng.ng_Flags = PLACETEXT_IN;
    for (i = 0; i < 6; i++) {
        ng.ng_LeftEdge = left + i * 324 / 5;
        ng.ng_GadgetText = (STRPTR)b[i].text; ng.ng_GadgetID = b[i].id;
        g = CreateGadget(BUTTON_KIND, g, &ng, TAG_DONE);
    }
    ng.ng_TopEdge += 20; ng.ng_Flags = PLACETEXT_LEFT;
    ng.ng_LeftEdge = left + 36; ng.ng_Width = 180;
    ng.ng_GadgetText = (STRPTR)"Say"; ng.ng_GadgetID = A_SAY;
    saygad = g = CreateGadget(STRING_KIND, g, &ng, GTST_String, (ULONG)"Type here, press Return",
                              GTST_MaxChars, 120, TAG_DONE);
    ng.ng_LeftEdge = left + 284; ng.ng_Width = 100;
    ng.ng_GadgetText = (STRPTR)"Volume"; ng.ng_GadgetID = A_VOLUME;
    g = CreateGadget(SLIDER_KIND, g, &ng, GTSL_Min, 0, GTSL_Max, 64, GTSL_Level, volume,
                     GA_RelVerify, TRUE, TAG_DONE);
    return g != NULL;
}

static void get_pens(void)
{
    static const UBYTE fixed[4][3] = { {0,0,0}, {255,255,255}, {230,20,20}, {170,170,170} };
    int i, r, g, b;
    for (i = 0; i < 20; i++) {
        if (i < 16) { r = 128 + sine[i * 16]; g = 128 + sine[(i * 16 + 85) & 255]; b = 128 + sine[(i * 16 + 170) & 255]; }
        else { r = fixed[i - 16][0]; g = fixed[i - 16][1]; b = fixed[i - 16][2]; }
        pens[i] = ObtainBestPen(screen->ViewPort.ColorMap, r * 0x1010101UL, g * 0x1010101UL, b * 0x1010101UL,
                                OBP_Precision, PRECISION_GUI, TAG_DONE);
        if (pens[i] < 0) break;
        npens = i + 1;
    }
    for (; i < 20; i++) pens[i] = i == 17 ? 2 : i == 19 ? 0 : i == 18 ? 3 : 1;
}

int main(void)
{
    struct MsgPort *tport = NULL;
    struct timerequest *tr = NULL;
    BOOL timer = FALSE, waiting = FALSE;
    const char *problem = "It needs Workbench 3.1.";
    struct DateStamp was, now;
    int frames = 0, i, result = 20;

    if (GfxBase->LibNode.lib_Version < 40 || !(screen = LockPubScreen(NULL))) goto done;
    problem = "The window could not be opened.";
    vi = GetVisualInfo(screen, TAG_DONE);
    font = OpenFont(&topaz);
    if (!vi || !font || !make_gadgets()) goto done;
    menu = CreateMenus(newmenu, TAG_DONE);
    if (!menu || !LayoutMenus(menu, vi, GTMN_NewLookMenus, TRUE, TAG_DONE)) goto done;
    problem = "Sound or timer set-up failed.";
    aport = CreateMsgPort(); vport = CreateMsgPort(); tport = CreateMsgPort();
    ioL = AllocVec(sizeof *ioL, MEMF_PUBLIC | MEMF_CLEAR);
    ioR = AllocVec(sizeof *ioR, MEMF_PUBLIC | MEMF_CLEAR);
    ioC = AllocVec(sizeof *ioC, MEMF_PUBLIC | MEMF_CLEAR);
    voice = AllocVec(sizeof *voice, MEMF_PUBLIC | MEMF_CLEAR);
    tr = (struct timerequest *)CreateIORequest(tport, sizeof *tr);
    if (!aport || !vport || !tr || !ioL || !ioR || !ioC || !voice) goto done;
    if (OpenDevice((STRPTR)"timer.device", UNIT_VBLANK, (struct IORequest *)tr, 0)) goto done;
    timer = TRUE;
    problem = "The window could not be opened.";
    get_pens();
    ball_setup();

    win = OpenWindowTags(NULL,
        WA_Title, (ULONG)"TestDrive", WA_ScreenTitle, (ULONG)"TestDrive - hold the right mouse button for the menus",
        WA_Left, 60, WA_Top, 30, WA_InnerWidth, INW, WA_InnerHeight, INH, WA_AutoAdjust, TRUE,
        WA_Gadgets, (ULONG)gads, WA_PubScreen, (ULONG)screen,
        WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_CloseGadget, TRUE, WA_Activate, TRUE,
        WA_ReportMouse, TRUE, WA_NewLookMenus, TRUE,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_REFRESHWINDOW | IDCMP_MENUPICK | IDCMP_MOUSEBUTTONS |
                  IDCMP_MOUSEMOVE | BUTTONIDCMP | STRINGIDCMP | SLIDERIDCMP,
        TAG_DONE);
    if (!win) goto done;
    cx = win->BorderLeft + 8; cy = win->BorderTop + 6;
    SetFont(win->RPort, font);
    SetMenuStrip(win, menu);
    GT_RefreshWindow(win, NULL);
    DrawBevelBox(win->RPort, cx - 2, cy - 1, CW + 4, CH + 2, GT_VisualInfo, (ULONG)vi, GTBB_Recessed, TRUE, TAG_DONE);
    set_mode(M_BALL);
    status("Hold the right mouse button to see the menus");
    DateStamp(&was);

    while (running) {
        struct IntuiMessage *msg;
        if (!waiting && mode != M_NONE && mode != M_DRAW) {     /* wake me at the next screen refresh (50 a second) */
            tr->tr_node.io_Command = TR_ADDREQUEST;
            tr->tr_time.tv_secs = 0; tr->tr_time.tv_micro = 1000;
            SendIO((struct IORequest *)tr);
            waiting = TRUE;
        }
        Wait(1UL << win->UserPort->mp_SigBit | 1UL << aport->mp_SigBit |
             1UL << vport->mp_SigBit | 1UL << tport->mp_SigBit);

        if (playing && CheckIO((struct IORequest *)ioL) && CheckIO((struct IORequest *)ioR)) sound_end(FALSE);
        if (speaking && CheckIO((struct IORequest *)voice)) {
            int e = voice->message.io_Error;
            speech_end(FALSE);
            if (e) { char s[50]; format(s, "The voice stopped with error %ld", (LONG)e); status(s); }
        }
        while (running && (msg = GT_GetIMsg(win->UserPort)) != NULL) {
            ULONG cls = msg->Class;
            UWORD code = msg->Code;
            int mx = msg->MouseX - cx, my = msg->MouseY - cy;
            struct Gadget *g = (struct Gadget *)msg->IAddress;
            GT_ReplyIMsg(msg);
            switch (cls) {
            case IDCMP_CLOSEWINDOW: running = FALSE; break;
            case IDCMP_REFRESHWINDOW: GT_BeginRefresh(win); showall(); GT_EndRefresh(win, TRUE); break;
            case IDCMP_MENUPICK:
                while (running && code != MENUNULL) {
                    struct MenuItem *item = ItemAddress(menu, code);
                    if (!item) break;
                    action((ULONG)GTMENUITEM_USERDATA(item), item);
                    code = item->NextSelect;
                }
                break;
            case IDCMP_GADGETUP:
            case IDCMP_GADGETDOWN:
                if (g->GadgetID == A_VOLUME) set_volume(code);
                else if (cls == IDCMP_GADGETUP) action(g->GadgetID, NULL);
                break;
            case IDCMP_MOUSEBUTTONS:
                drawing = mode == M_DRAW && code == SELECTDOWN && mx >= 0 && my >= 0 && mx < CW && my < CH;
                if (drawing) { lastx = mx; lasty = my; draw_to(mx, my); }
                break;
            case IDCMP_MOUSEMOVE:               /* the slider sends these too */
                if (g && g != (struct Gadget *)win && g->GadgetID == A_VOLUME) set_volume(code);
                else if (drawing) draw_to(mx, my);
                break;
            }
        }
        if (waiting && CheckIO((struct IORequest *)tr)) {
            WaitIO((struct IORequest *)tr);
            waiting = FALSE;
            if (!running) break;
            if (mode == M_BALL) draw_ball();
            if (mode == M_STARS) draw_stars();
            if (mode == M_PLASMA) draw_plasma();
            frames++;
            DateStamp(&now);
            i = (now.ds_Minute - was.ds_Minute) * 3000 + now.ds_Tick - was.ds_Tick;
            if (i < 0 || i >= 100) {
                char s[60];
                if (i > 0) {
                    format(s, "TestDrive - %ld pictures a second", (LONG)(frames * 50 / i));
                    static char title[60];
                    strcpy(title, s);
                    SetWindowTitles(win, (STRPTR)title, (STRPTR)-1);
                }
                was = now; frames = 0;
            }
        }
    }
    result = 0;

done:   /* AmigaOS does not tidy up after a program: give everything back, in reverse. */
    if (result) {
        struct EasyStruct es = { sizeof es, 0, (STRPTR)"TestDrive", (STRPTR)"TestDrive cannot start.\n%s", (STRPTR)"OK" };
        EasyRequest(NULL, &es, NULL, (ULONG)problem);
    }
    if (waiting) { AbortIO((struct IORequest *)tr); WaitIO((struct IORequest *)tr); }
    sound_end(TRUE);
    speech_end(TRUE);
    if (win) { ClearMenuStrip(win); CloseWindow(win); }
    for (i = 0; i < npens; i++) ReleasePen(screen->ViewPort.ColorMap, pens[i]);
    if (timer) CloseDevice((struct IORequest *)tr);
    if (tr) DeleteIORequest((struct IORequest *)tr);
    FreeVec(voice); FreeVec(ioC); FreeVec(ioR); FreeVec(ioL);
    if (tport) DeleteMsgPort(tport);
    if (vport) DeleteMsgPort(vport);
    if (aport) DeleteMsgPort(aport);
    if (TranslatorBase) CloseLibrary(TranslatorBase);
    FreeMenus(menu);
    FreeGadgets(gads);
    if (font) CloseFont(font);
    if (vi) FreeVisualInfo(vi);
    if (screen) UnlockPubScreen(NULL, screen);
    return result;
}
