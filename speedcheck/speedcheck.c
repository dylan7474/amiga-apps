/* SpeedCheck: which kind of screen runs at full speed?  THEA1200 is an emulator, and when
   it falls behind, the Amiga's own clocks fall behind with it.  So this compares them
   with the battery clock.  No sound.  Writes PROGDIR:SpeedCheck.txt.  Esc stops it. */
#include <exec/memory.h>
#include <graphics/gfxbase.h>
#include <graphics/modeid.h>
#include <intuition/intuition.h>
#include <resources/battclock.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include <proto/battclock.h>
#include <stdarg.h>
#include <string.h>

struct Library *BattClockBase;
extern struct GfxBase *GfxBase;
#define VB (*(volatile ULONG *)&GfxBase->VBCounter)     /* changes by itself: always look again */
#define W 320
#define H 200
enum { IDLE, SPIN, PIXELS, BLITS };
static const struct { const char *name; BYTE planes, work; } step[] = {     /* planes 0 = a window on Workbench */
    { "Workbench window, nothing moving", 0, IDLE },
    { "Workbench window, whole picture redrawn", 0, PIXELS },
    { "Own screen, 32 colours, still", 5, IDLE },
    { "Own screen, 32 colours, processor busy", 5, SPIN },
    { "Own screen, 32 colours, moving", 5, BLITS },
    { "Own screen, 8 colours, still", 3, IDLE },
    { "Own screen, 8 colours, moving", 3, BLITS },
};
#define STEPS (sizeof step / sizeof step[0])
static const UWORD putch[] = { 0x16c0, 0x4e75 };
static char report[1500];
static int used;
static void format(char *out, const char *fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    RawDoFmt((STRPTR)fmt, (APTR)a, (void (*)())putch, out);
    va_end(a);
}
static void note(const char *s) { while (*s && used < 1498) report[used++] = *s++; }

int main(void)
{
    UBYTE *pic = AllocVec(W * (H + 64), MEMF_ANY);
    char s[160];
    BPTR f;
    int i, x, y;
    BOOL stop = FALSE;

    BattClockBase = OpenResource((STRPTR)BATTCLOCKNAME);
    if (!pic || !BattClockBase || GfxBase->LibNode.lib_Version < 40) { FreeVec(pic); return 20; }
    for (y = 0; y < H + 64; y++) for (x = 0; x < W; x++) pic[y * W + x] = ((x ^ y) >> 4) & 3;

    for (i = 0; i < STEPS && !stop; i++) {
        struct Screen *scr = NULL;
        struct Window *win;
        struct IntuiMessage *msg;
        ULONG begin, last, sec, now, s0 = 0, v0 = 0, s1 = 0, v1 = 0;
        LONG rounds = 0, tenths;
        if (step[i].planes) {
            scr = OpenScreenTags(NULL, SA_DisplayID, PAL_MONITOR_ID | LORES_KEY, SA_Width, W, SA_Height, 256,
                                 SA_Depth, step[i].planes, SA_Quiet, TRUE, SA_ShowTitle, FALSE, SA_Type, CUSTOMSCREEN, TAG_DONE);
            win = scr ? OpenWindowTags(NULL, WA_CustomScreen, (ULONG)scr, WA_Width, W, WA_Height, 256, WA_Borderless, TRUE,
                                       WA_Backdrop, TRUE, WA_Activate, TRUE, WA_IDCMP, IDCMP_RAWKEY, TAG_DONE) : NULL;
        } else
            win = OpenWindowTags(NULL, WA_Left, 40, WA_Top, 40, WA_InnerWidth, W, WA_InnerHeight, H + 20, WA_Title, (ULONG)"SpeedCheck",
                                 WA_DragBar, TRUE, WA_Activate, TRUE, WA_IDCMP, IDCMP_RAWKEY, TAG_DONE);
        if (win) {
            struct RastPort *rp = win->RPort;
            int ox = win->BorderLeft, oy = win->BorderTop;
            SetAPen(rp, 1); SetDrMd(rp, JAM2);
            format(s, "%ld of %ld", (LONG)i + 1, (LONG)STEPS);
            Move(rp, ox + 4, oy + H + 12); Text(rp, (STRPTR)s, strlen(s));
            if (step[i].work == BLITS) for (x = 0; x < 8; x++) { SetAPen(rp, x + 1); RectFill(rp, x * 24 + 8, 20, x * 24 + 24, 100); }
            WaitTOF();
            begin = last = VB; sec = ReadBattClock();
            while (VB - begin < 400 && !stop) {
                if (step[i].work == SPIN) while (VB == last) ;
                else while (VB == last) WaitTOF();
                last = VB;
                if ((now = ReadBattClock()) != sec) {
                    sec = now;
                    if (!s0) { s0 = now; v0 = last; }
                    s1 = now; v1 = last;
                }
                if (step[i].work == PIXELS)
                    WriteChunkyPixels(rp, ox, oy, ox + W - 1, oy + H - 1, pic + (rounds & 63) * W, W);
                if (step[i].work == BLITS) {            /* about as much as the game draws */
                    ClipBlit(rp, 4, 20, rp, 4 + ((rounds & 1) ? 1 : 0), 20, 196, 84, 0xc0);
                    for (x = 0; x < 20; x++) ClipBlit(rp, 8, 30, rp, x * 14 + 4, 120 + (rounds & 31), 16, 16, 0xc0);
                    WaitBlit();
                }
                rounds++;
                while ((msg = (struct IntuiMessage *)GetMsg(win->UserPort)) != NULL) {
                    if (msg->Code == 0x45) stop = TRUE;
                    ReplyMsg((struct Message *)msg);
                }
            }
            tenths = s1 > s0 ? (v1 - v0) * 10 / (s1 - s0) : 0;
            format(s, "%ld %s: %ld.%ld screens a second (%ld in %ld s), %ld pictures in 400\n", (LONG)i + 1, step[i].name,
                   tenths / 10, tenths % 10, (LONG)(v1 - v0), (LONG)(s1 - s0), rounds);
            CloseWindow(win);
        } else format(s, "%ld %s: would not open\n", (LONG)i + 1, step[i].name);
        note(s);
        if (scr) CloseScreen(scr);
    }
    FreeVec(pic);
    if ((f = Open((STRPTR)"PROGDIR:SpeedCheck.txt", MODE_NEWFILE)) != 0) { Write(f, report, used); Close(f); }
    return 0;
}
