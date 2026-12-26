/* Radar1090 for the Amiga 1200: live aircraft from a dump1090 receiver on the network.
   Based on our SDL2 program github.com/dylan7474/radar1090.  Workbench 3.1, AGA.

   How the picture is made (640 x 256, 256 colours):
     planes 0-5  never change: which of the 60 sectors of the circle a dot is in
     planes 6-7  text and aircraft: 1 = green, 2 = white, 3 = red
   The turning beam, its glow and the fading of the aircraft are only colours that
   change, so there is almost nothing to draw. */
#include <exec/types.h>
#include <exec/memory.h>
#include <devices/audio.h>
#include <graphics/gfxbase.h>
#include <graphics/modeid.h>
#include <intuition/intuition.h>
#include <intuition/intuitionbase.h>
#include <intuition/screens.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <clib/alib_protos.h>
#include <stdarg.h>
#include <string.h>
#include "net.h"
#include "tables.h"

static const char version[] __attribute__((used)) = "$VER: Radar1090 1.0 (26.12.2026)";

#define W 640
#define H 256
#define CX 424                          /* the middle of the circle */
#define CY 128
#define R 100                           /* in lines; twice as many dots across */
#define SECTORS 60
#define LEFT 216                        /* aircraft are drawn inside this box */
#define RIGHT 632
#define UPPER 19
#define LOWER 238

enum { BACK = 0, RIM = 61, LINES };     /* planes 0-5: these, or 1-60 for the sectors. 0 is also the border */
enum { GREEN = 1, WHITE, RED };         /* planes 6-7 */

static struct Screen *scr;
static struct Window *win;
static struct TextFont *font;
static UWORD *nopointer;
static UBYTE *over[2];                  /* planes 6 and 7 */
static LONG perrow;
static BOOL running = TRUE;

static struct Plane plane[MAXPLANES];
static int planes, inbound_planes;
static UWORD order[MAXPLANES];          /* those in range, nearest first */
static int shown;
static struct Blip { char hex[8], name[10]; WORD on, x, y, heading, bearing, inbound, minutes, x0, y0, x1, y1; } blip[MAXPLANES];

static const UWORD ranges[] = { 5, 10, 25, 50, 100, 150, 200, 300 };
static const UWORD speeds[] = { 90, 180, 270, 360 };
static int range = 4, speed = 1, volume = 10, labels = 1, speed_mode;
static LONG alert_km = 5;
static char message[40];
static int message_time, hint, hint_time;

#define VB (*(volatile ULONG *)&GfxBase->VBCounter)

static const UWORD putch[] = { 0x16c0, 0x4e75 };        /* move.b d0,(a3)+ ; rts */
static void format(char *out, const char *fmt, ...)     /* numbers must be LONG: %ld */
{
    va_list a;
    va_start(a, fmt);
    RawDoFmt((STRPTR)fmt, (APTR)a, (void (*)())putch, out);
    va_end(a);
}

/* ---- sound: a short beep, its pitch tells the height ------------------------- */

#define RATE 22050
#define BEEP 1102                       /* 50 ms */
static struct MsgPort *aport;
static struct IOAudio *aio;
static BYTE *beeps[3];
static BOOL sound_ok, beeping;

static void sound_open(void)
{
    static const UWORD hz[3] = { 800, 1200, 1800 };
    static UBYTE any[] = { 1, 2, 4, 8 };
    int i, k;
    if (!(aport = CreateMsgPort()) || !(aio = (struct IOAudio *)CreateIORequest(aport, sizeof *aio))) return;
    for (i = 0; i < 3; i++) {
        ULONG turn = 0;
        if (!(beeps[i] = AllocVec(BEEP, MEMF_CHIP))) return;
        for (k = 0; k < BEEP; k++, turn += hz[i] * 360UL * 64 / RATE) {
            int loud = k < 100 ? k : k > BEEP - 101 ? BEEP - 1 - k : 100;   /* starts and ends softly: no click */
            beeps[i][k] = sine[(turn >> 6) % 360] * loud / 100 * 90 >> 14;
        }
    }
    aio->ioa_Request.io_Message.mn_Node.ln_Pri = 0;
    aio->ioa_Data = any;
    aio->ioa_Length = sizeof any;
    sound_ok = !OpenDevice((STRPTR)"audio.device", 0, (struct IORequest *)aio, 0);
}
static void beep(LONG feet)
{
    if (!sound_ok || !volume) return;
    if (beeping) {
        if (!CheckIO((struct IORequest *)aio)) return;
        WaitIO((struct IORequest *)aio);
    }
    aio->ioa_Request.io_Command = CMD_WRITE;
    aio->ioa_Request.io_Flags = ADIOF_PERVOL;
    aio->ioa_Data = (UBYTE *)beeps[feet == NOTHING ? 1 : feet < 10000 ? 0 : feet < 30000 ? 1 : 2];
    aio->ioa_Length = BEEP;
    aio->ioa_Period = ((GfxBase->DisplayFlags & PAL) ? 3546895 : 3579545) / RATE;
    aio->ioa_Volume = volume * 64 / 20;
    aio->ioa_Cycles = 1;
    BeginIO((struct IORequest *)aio);
    beeping = TRUE;
}
static void sound_close(void)
{
    int i;
    if (beeping) WaitIO((struct IORequest *)aio);
    if (sound_ok) CloseDevice((struct IORequest *)aio);
    for (i = 0; i < 3; i++) FreeVec(beeps[i]);
    if (aio) DeleteIORequest((struct IORequest *)aio);
    if (aport) DeleteMsgPort(aport);
}

/* ---- colours ------------------------------------------------------------------ */

static ULONG table[3 * (SECTORS * 3 + 1) + 1];

static ULONG *colour(ULONG *t, int r, int g, int b)
{
    *t++ = (ULONG)r * 0x01010101; *t++ = (ULONG)g * 0x01010101; *t++ = (ULONG)b * 0x01010101;
    return t;
}
/* turn: where the beam is, in 1/64 of a degree */
static void glow(LONG turn, BOOL flash)
{
    static UBYTE fade[256];
    ULONG *a = table, *b = a + SECTORS * 3 + 1, *c = b + SECTORS * 3 + 1;
    int s, i;
    if (!fade[0]) {                             /* 255 falling to 0, fast at first */
        long v = 255L << 8;
        for (i = 0; i < 256; i++) { fade[i] = v >> 8; v -= v / 46; }
    }
    *a++ = ((ULONG)SECTORS << 16) | 1;
    *b++ = ((ULONG)SECTORS << 16) | 129;
    *c++ = ((ULONG)SECTORS << 16) | 193;
    for (s = 0; s < SECTORS; s++) {
        LONG age = turn - s * 6 * 64;           /* since the beam came in at this sector's edge */
        int f, l, k;
        if (age < 0) age += 360 * 64;
        k = age * 255 / (360 * 64);
        f = fade[k];
        if (age < 6 * 64) f = f * age / (6 * 64);               /* the beam is still coming in */
        a = colour(a, 12 + f / 8, 16 + f * 150 / 255, 20 + f * 70 / 255);
        l = 70 + (255 - k) * 185 / 255;         /* aircraft: never quite gone */
        if (age < 6 * 64) l = 70 + 185 * age / (6 * 64);
        b = colour(b, l * 7 / 8, l, l * 7 / 8);
        if (flash) l = l * 5 / 8;
        c = colour(c, l, l / 3, l / 3);
    }
    table[3 * (SECTORS * 3 + 1)] = 0;
    LoadRGB32(&scr->ViewPort, table);
}
static void fixed_colours(void)
{
    static ULONG t[4 * 11 + 1];
    ULONG *p = t;
    int k;
    for (k = 0; k < 4; k++) {
        *p++ = (1UL << 16) | (k * 64 + BACK);
        p = k == 0 ? colour(p, 12, 16, 20) : k == GREEN ? colour(p, 0, 200, 100) : k == WHITE ? colour(p, 240, 240, 240) : colour(p, 255, 80, 80);
        *p++ = (2UL << 16) | (k * 64 + RIM);
        p = k < 2 ? colour(p, 0, 200, 100) : k == WHITE ? colour(p, 90, 170, 120) : colour(p, 190, 70, 60);     /* the rim */
        p = k < 2 ? colour(p, 0, 110, 60) : k == WHITE ? colour(p, 80, 140, 100) : colour(p, 170, 60, 50);      /* rings, cross */
    }
    *p = 0;
    LoadRGB32(&scr->ViewPort, t);
}

/* ---- drawing: straight into planes 6 and 7 ------------------------------------- */

static void words(int column, int y, int width, int pen, const char *s)  /* on 8-dot columns, wipes what was there */
{
    int i, k, p, n = strlen(s);
    UBYTE *g = (UBYTE *)font->tf_CharData;
    for (i = 0; i < width; i++) {
        int c = i < n ? (UBYTE)s[i] : ' ';
        ULONG at = ((ULONG *)font->tf_CharLoc)[c - font->tf_LoChar] >> 19;
        for (p = 0; p < 2; p++) for (k = 0; k < 8; k++)
            over[p][(y + k) * perrow + column + i] = (pen >> p) & 1 ? g[k * font->tf_Modulo + at] : 0;
    }
}
static void big_words(int column, int y, int width, int pen, const char *s)      /* twice the size */
{
    int i, k, p, b, n = strlen(s);
    UBYTE *g = (UBYTE *)font->tf_CharData;
    for (i = 0; i < width; i++) {
        int c = i < n ? (UBYTE)s[i] : ' ';
        ULONG at = ((ULONG *)font->tf_CharLoc)[c - font->tf_LoChar] >> 19;
        for (k = 0; k < 16; k++) {
            UBYTE v = g[(k >> 1) * font->tf_Modulo + at];
            UWORD w = 0;
            for (b = 0; b < 8; b++) if (v & (128 >> b)) w |= 0xc000 >> (2 * b);
            for (p = 0; p < 2; p++) {
                UBYTE *d = over[p] + (y + k) * perrow + column + 2 * i;
                d[0] = (pen >> p) & 1 ? w >> 8 : 0;
                d[1] = (pen >> p) & 1 ? w : 0;
            }
        }
    }
}
static void dot(int x, int y, int pen)
{
    LONG at;
    if (x < LEFT || x >= RIGHT || y < UPPER || y >= LOWER) return;
    at = y * perrow + (x >> 3);
    if (pen & 1) over[0][at] |= 128 >> (x & 7);
    if (pen & 2) over[1][at] |= 128 >> (x & 7);
}
static void small_words(int x, int y, int pen, const char *s)            /* anywhere, added to what is there */
{
    UBYTE *g = (UBYTE *)font->tf_CharData;
    int k, b;
    for (; *s; s++, x += 8) {
        ULONG at = ((ULONG *)font->tf_CharLoc)[(UBYTE)*s - font->tf_LoChar] >> 19;
        for (k = 0; k < 8; k++) {
            UBYTE v = g[k * font->tf_Modulo + at];
            for (b = 0; v; b++, v <<= 1) if (v & 128) dot(x + b, y + k, pen);
        }
    }
}
static void draw_blip(struct Blip *b)           /* the shape of an aircraft, nose to its heading */
{
    int s = sine[b->heading], c = sine[(b->heading + 90) % 360], i, k, pen = b->inbound ? RED : WHITE;
    for (k = -9; k <= 9; k++) for (i = -19; i <= 19; i++) {     /* turn every dot back and look it up */
        int u = ((i * c >> 1) + k * s + (15 << 13)) >> 14, v = (k * c - (i * s >> 1) + (15 << 13)) >> 14;
        if (u >= 0 && u < 15 && v >= 0 && v < 15 && (shape[v] & (0x4000 >> u))
            && (b->x + i - CX) * (b->x + i - CX) / 4 + (b->y + k - CY) * (b->y + k - CY) < R * R) dot(b->x + i, b->y + k, pen);
    }
    if (labels || b->inbound) {
        char t[24];
        int x, down = b->y - CY;
        if (b->inbound && b->minutes >= 0) format(t, "%s %ldm", b->name, (LONG)b->minutes);
        else strcpy(t, b->name);
        x = b->x + 20;
        if (x + 8 * (int)strlen(t) > CX + root(4UL * (R * R + 1 - down * down))) x = b->x - 18 - 8 * strlen(t);
        small_words(x, b->y - 4, pen, t);
    }
}
static void wipe(struct Blip *b)                /* rub one out and mend its neighbours */
{
    int p, y, i;
    if (!b->on) return;
    b->on = 0;
    for (p = 0; p < 2; p++) for (y = b->y0; y < b->y1; y++) memset(over[p] + y * perrow + b->x0, 0, b->x1 - b->x0);
    for (i = 0; i < MAXPLANES; i++)
        if (blip[i].on && blip[i].x0 < b->x1 && blip[i].x1 > b->x0 && blip[i].y0 < b->y1 && blip[i].y1 > b->y0) draw_blip(&blip[i]);
}
static void wipe_all(void)
{
    int p, y, i;
    for (i = 0; i < MAXPLANES; i++) blip[i].on = 0;
    for (p = 0; p < 2; p++) for (y = UPPER; y < LOWER; y++) memset(over[p] + y * perrow + LEFT / 8, 0, (RIGHT - LEFT) / 8);
}
static void put_blip(struct Plane *a)
{
    struct Blip *b = NULL;
    LONG far = ranges[range] * 100L;
    int i, wide;
    for (i = 0; i < MAXPLANES; i++) if (blip[i].on && !strcmp(blip[i].hex, a->hex)) wipe(&blip[i]);
    for (i = 0; i < MAXPLANES && !b; i++) if (!blip[i].on) b = &blip[i];
    if (!b) return;
    strcpy(b->hex, a->hex);
    strcpy(b->name, a->flight[0] ? a->flight : a->hex);
    b->x = CX + a->east * (2 * R) / far;
    b->y = CY - a->north * R / far;
    b->heading = a->track == NOTHING ? a->bearing / 10 : a->track % 360;
    b->bearing = a->bearing; b->inbound = a->inbound; b->minutes = a->minutes;
    wide = labels || b->inbound ? 20 + 8 * 14 : 20;
    b->x0 = (b->x - wide < LEFT ? LEFT : b->x - wide) / 8;
    b->x1 = ((b->x + wide > RIGHT ? RIGHT : b->x + wide) + 7) / 8;
    b->y0 = b->y - 10 < UPPER ? UPPER : b->y - 10;
    b->y1 = b->y + 10 > LOWER ? LOWER : b->y + 10;
    b->on = 1;
    draw_blip(b);
}

/* The circle: every dot gets the number of its sector.  Only once, at the start. */
static void draw_circle(void)
{
    static UBYTE row[W];
    static const UBYTE rings[] = { R, R * 2 / 3, R / 3 };
    int y, i, k;
    for (y = 0; y < H; y++) {
        int d = CY - y, a = d < 0 ? -d : d, half;       /* d: lines above the middle */
        memset(row, BACK, W);
        if (a <= R) {
            half = root(4UL * (R * R - a * a));
            for (i = -half; i < half; i++) row[CX + i] = 1;
            if (!d) for (i = 0; i < half; i++) { row[CX + i] = 16; row[CX - 1 - i] = 46; }
            else {                                      /* where the edges of the sectors cross this line */
                int x = CX - half, end;
                for (k = -15; k < 15; k++) {            /* from the left (-90 degrees) to the right */
                    end = k == 14 ? CX + half : CX + (int)((2 * a * tangent[k + 15] + 32768) >> 16);
                    if (end > CX + half) end = CX + half;
                    for (; x < end; x++) row[x] = 1 + (d > 0 ? (k + 60) % 60 : 29 - k);
                }
            }
            for (i = LINES, k = 2; k >= 0; k--) {       /* rings, smallest first */
                int r = rings[k], in, from, to;
                in = k ? r : r - 1;                     /* the rim is thicker */
                if (!k) i = RIM;
                if (a > r) continue;
                to = root(4UL * (r * r - a * a));
                from = a >= in ? 0 : root(4UL * (in * in - (a + 1) * (a + 1)));
                if (from >= to) from = to - 1;
                if (from < 0) from = 0;
                for (; from < to; from++) row[CX + from] = row[CX - 1 - from] = i;
            }
            if (a < R - 1) row[CX] = LINES;
            if (!d) for (i = -half + 3; i < half - 3; i++) row[CX + i] = LINES;
        }
        WriteChunkyPixels(&scr->RastPort, 0, y, W - 1, y, row, W);
    }
    words(CX / 8, 10, 1, GREEN, "N"); words(CX / 8, 238, 1, GREEN, "S");
    words(26, CY - 4, 1, GREEN, "W"); words(79, CY - 4, 1, GREEN, "E");
}

/* ---- the panel on the left ------------------------------------------------------ */

static const char *kilometres(char *t, LONG d) { format(t, "%ld.%ld", d / 100, d / 10 % 10); return t; }
static void known(char *t, LONG v) { if (v == NOTHING) strcpy(t, "-"); else format(t, "%ld", v); }

static void panel(void)
{
    char s[60], k[12], f[12], v[12];
    int i;
    struct Plane *a;
    if (inbound_planes) {
        strcpy(s, "INBOUND");
        for (i = 0; i < shown && strlen(s) < 40; i++) if ((a = &plane[order[i]])->inbound) {
            strcat(s, " "); strcat(s, a->flight[0] ? a->flight : a->hex);
        }
        words(1, 18, 25, RED, s);
    } else words(1, 18, 25, GREEN, "");
    words(1, 32, 25, GREEN, "NEAREST");
    if (shown) {
        a = &plane[order[0]];
        big_words(1, 43, 8, a->inbound ? RED : WHITE, a->flight[0] ? a->flight : a->hex);
        format(s, "Distance %s km", kilometres(k, a->dist)); words(1, 63, 25, WHITE, s);
        known(k, a->alt); format(s, "Altitude %s ft", k); words(1, 73, 25, WHITE, s);
        known(k, a->speed); format(s, "Speed    %s kt", k); words(1, 83, 25, WHITE, s);
    } else {
        big_words(1, 43, 8, WHITE, "");
        words(1, 63, 25, WHITE, net_problem ? "" : home_known ? "Nothing in range" : "Scanning...");
        words(1, 73, 25, WHITE, ""); words(1, 83, 25, WHITE, "");
    }
    words(1, 100, 25, GREEN, "FLIGHT     KM   FEET  KT");
    for (i = 0; i < 9; i++) {
        s[0] = 0;
        a = i + 1 < shown ? &plane[order[i + 1]] : NULL;
        if (a) {
            kilometres(k, a->dist); known(f, a->alt); known(v, a->speed);
            format(s, "%-8s%5s %6s %3s", a->flight[0] ? a->flight : a->hex, k, f, v);
        }
        words(0, 111 + i * 9, 1, RED, a && a->inbound ? ">" : "");      /* not by colour alone */
        words(1, 111 + i * 9, 25, a && a->inbound ? RED : WHITE, s);
    }
    format(s, "Range %ld km  Alert %ld km", (LONG)ranges[range], alert_km); words(1, 202, 25, GREEN, s);
    format(s, "In range %ld of %ld", (LONG)shown, (LONG)planes); words(1, 212, 25, GREEN, s);
    if (net_problem) { format(s, "Link: %s", net_problem); words(1, 222, 25, RED, s); }
    else words(1, 222, 25, GREEN, "Link: OK");
}
static void help(void)                          /* one key at a time, a new one every 4 seconds */
{
    static const char *keys[] = { "Up/Down: range", "Left/Right: alert range", "+ and -: volume",
                                  "M: + and - set the speed", "L: names on or off", "Esc: quit" };
    if (message_time) words(1, 240, 25, WHITE, message);
    else words(1, 240, 25, GREEN, keys[hint]);
}
static void say(const char *f, LONG v)
{
    format(message, f, v);
    message_time = 75;
    help();
}

/* ---- working ---------------------------------------------------------------------- */

static void sort_planes(void)
{
    LONG far = ranges[range] * 100L;
    int i, k;
    shown = inbound_planes = 0;
    for (i = 0; i < planes; i++) {
        work_out(&plane[i], home_lat, home_lon, alert_km * 100);
        if (plane[i].dist >= far) continue;
        for (k = shown++; k > 0 && plane[order[k - 1]].dist > plane[i].dist; k--) order[k] = order[k - 1];
        order[k] = i;
        inbound_planes += plane[i].inbound;
    }
}
static BOOL crossed(LONG from, LONG to, LONG bearing)   /* did the beam pass it? 1/64 degree; to can be above 360 */
{
    bearing = bearing * 64 / 10;
    return (bearing >= from && bearing < to) || (bearing + 360 * 64 >= from && bearing + 360 * 64 < to);
}
static void sweep(LONG from, LONG to)
{
    int i, k;
    for (i = 0; i < shown; i++) {
        struct Plane *a = &plane[order[i]];
        struct Blip *b = NULL;
        BOOL hit = crossed(from, to, a->bearing);
        for (k = 0; k < MAXPLANES && !b; k++) if (blip[k].on && !strcmp(blip[k].hex, a->hex)) b = &blip[k];
        if (!hit && b && crossed(from, to, b->bearing)) {       /* it moved, but not in front of the beam */
            LONG ahead = a->bearing * 64L / 10 - to % (360 * 64);
            if (ahead < 0) ahead += 360 * 64;
            hit = ahead > 180 * 64;
        }
        if (hit) { put_blip(a); beep(a->alt); }
    }
    for (k = 0; k < MAXPLANES; k++) if (blip[k].on && crossed(from, to, blip[k].bearing)) {     /* gone? */
        for (i = 0; i < shown; i++) if (!strcmp(plane[order[i]].hex, blip[k].hex)) break;
        if (i == shown) wipe(&blip[k]);
    }
}
static void key(int k)
{
    int new_range = range;
    switch (k) {
    case 0x45: case 0x10: running = FALSE; return;                      /* Esc, Q */
    case 0x37: speed_mode ^= 1; say(speed_mode ? "+ - changes the speed" : "+ - changes the volume", 0); return;
    case 0x0c: case 0x5e:                                               /* + */
        if (speed_mode) { if (speed < 3) speed++; } else if (volume < 20) volume++;
        break;
    case 0x0b: case 0x4a:                                               /* - */
        if (speed_mode) { if (speed > 0) speed--; } else if (volume > 0) volume--;
        break;
    case 0x4c: if (range < 7) new_range++; break;
    case 0x4d: if (range > 0) new_range--; break;
    case 0x4f: if (alert_km > 1) alert_km--; break;
    case 0x4e: if (alert_km < 99) alert_km++; break;
    case 0x28: labels ^= 1; wipe_all(); say(labels ? "Names on" : "Names off", 0); return;      /* L */
    default: return;
    }
    if (k == 0x4c || k == 0x4d) { range = new_range; wipe_all(); say("Range: %ld km", ranges[range]); }
    else if (k == 0x4e || k == 0x4f) say("Alert: %ld km", alert_km);
    else if (speed_mode) say("Speed: %ld degrees/s", speeds[speed]);
    else say("Volume: %ld", volume);
    sort_planes(); panel();
}

/* ---- start and end ------------------------------------------------------------------- */

static BOOL open_screen(void)
{
    static struct TextAttr topaz = { (STRPTR)"topaz.font", 8, 0, FPF_ROMFONT };
    struct BitMap *bm;
    if (!(font = OpenFont(&topaz)) || font->tf_XSize != 8) return FALSE;
    if (!(nopointer = AllocVec(16, MEMF_CHIP | MEMF_CLEAR))) return FALSE;
    scr = OpenScreenTags(NULL, SA_DisplayID, PAL_MONITOR_ID | HIRES_KEY, SA_Width, W, SA_Height, H, SA_Depth, 8,
                         SA_Quiet, TRUE, SA_ShowTitle, FALSE, SA_Type, CUSTOMSCREEN, SA_Behind, TRUE,
                         SA_Title, (ULONG)"Radar1090", TAG_DONE);
    if (!scr) return FALSE;
    win = OpenWindowTags(NULL, WA_CustomScreen, (ULONG)scr, WA_Left, 0, WA_Top, 0, WA_Width, W, WA_Height, H,
                         WA_Backdrop, TRUE, WA_Borderless, TRUE, WA_Activate, TRUE, WA_RMBTrap, TRUE,
                         WA_NoCareRefresh, TRUE, WA_IDCMP, IDCMP_RAWKEY, TAG_DONE);
    if (!win) return FALSE;
    SetPointer(win, nopointer, 1, 16, 0, 0);
    bm = scr->RastPort.BitMap;
    if (GetBitMapAttr(bm, BMA_DEPTH) != 8 || !(GetBitMapAttr(bm, BMA_FLAGS) & BMF_STANDARD)) return FALSE;
    over[0] = bm->Planes[6]; over[1] = bm->Planes[7]; perrow = bm->BytesPerRow;
    return TRUE;
}
static void close_screen(void)
{
    if (win) { ClearPointer(win); CloseWindow(win); }
    if (scr) CloseScreen(scr);
    FreeVec(nopointer);
    if (font) CloseFont(font);
}
static BOOL settings(char *address, int size)   /* the first line that is not a remark */
{
    BPTR f = Open((STRPTR)"PROGDIR:Radar1090.settings", MODE_OLDFILE);
    BOOL found = FALSE;
    if (!f) return FALSE;
    while (!found && FGets(f, address, size)) {
        int n = strlen(address);
        while (n && (UBYTE)address[n - 1] <= ' ') address[--n] = 0;
        found = n && address[0] != ';';
    }
    Close(f);
    return found;
}
static int complain(const char *text)
{
    struct EasyStruct es = { sizeof es, 0, (STRPTR)"Radar1090", NULL, (STRPTR)"OK" };
    es.es_TextFormat = (STRPTR)text;
    EasyRequest(NULL, &es, NULL);
    return 20;
}

int main(void)
{
    static char address[256];
    ULONG last, seen = 0;
    LONG turn = 0;                              /* the beam, in 1/64 of a degree */
    BOOL flash = FALSE;

    if (GfxBase->LibNode.lib_Version < 40) return complain("Radar1090 needs Workbench 3.1.");
    if (!settings(address, sizeof address))
        return complain("The file Radar1090.settings is missing.\nIt must hold the address of the receiver, such as\nhttp://192.168.1.2:8080/data");
    if (!open_screen()) {
        close_screen();
        return complain("Radar1090 needs an Amiga with the AGA chips\nand 200 KB of free graphics memory.");
    }
    sound_open();
    fixed_colours(); glow(0, FALSE);
    draw_circle();
    words(1, 4, 25, GREEN, "RADAR 1090");
    panel(); help();
    ScreenToFront(scr);
    net_start(address);
    last = VB;

    while (running) {
        struct IntuiMessage *msg;
        ULONG now;
        LONG steps, to;
        WaitTOF();
        if (IntuitionBase->FirstScreen == scr && IntuitionBase->ActiveWindow != win && !(VB & 31))
            ActivateWindow(win);                /* we are in front, so the keys are for us */
        while (running && (msg = (struct IntuiMessage *)GetMsg(win->UserPort))) {
            UWORD code = msg->Code;
            ReplyMsg((struct Message *)msg);
            if (!(code & 128)) key(code);
        }
        if (fetched_turn != seen) {
            Forbid();
            planes = fetched_count; seen = fetched_turn;
            memcpy(plane, fetched[fetched_now], planes * sizeof plane[0]);
            Permit();
            sort_planes(); panel();
        }
        now = VB; steps = now - last; last = now;
        if (steps > 25) steps = 25;             /* after a long wait: no jump */
        if (message_time && (message_time -= steps) <= 0) { message_time = 0; help(); }
        if ((hint_time += steps) >= 200) { hint_time = 0; hint = (hint + 1) % 6; help(); }
        to = turn + steps * speeds[speed] * 64 / 50;
        sweep(turn, to);
        turn = to % (360 * 64);
        flash = now / 12 & 1;
        glow(turn, flash);
    }
    ScreenToBack(scr);
    net_stop();
    sound_close();
    close_screen();
    return 0;
}
