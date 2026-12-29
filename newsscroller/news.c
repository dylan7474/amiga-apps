/* NewsScroller for the Amiga 1200: rows of headlines, each with its own speed and colour.
   The text is drawn once; after that the copper only shows another part of it, so moving costs almost nothing.
   A second process gets the headlines from the BBC itself (net.c), so a slow network never stops the picture.
   Space = pause, 1 2 3 = size of the letters, + and - = speed, Esc = stop. */
#include <exec/memory.h>
#include <dos/dosextens.h>
#include <graphics/gfxbase.h>
#include <graphics/displayinfo.h>
#include <graphics/modeid.h>
#include <intuition/intuitionbase.h>
#include <hardware/custom.h>
#include <dos/dostags.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include <proto/diskfont.h>
#include <string.h>
#include "strips.h"
#include "net.h"

#define custom (*(volatile struct Custom *)0xdff000)
#define PIXELS 4096                   /* width of the drawing of one row */

const char version[] = "$VER: NewsScroller 0.3 (29.12.2026)";
struct IntuitionBase *IntuitionBase;
struct GfxBase *GfxBase;
struct Library *DiskfontBase;

static struct { const char *font; int size, wide; } sizes[3] = {
    { "helvetica.font", 18, 0 }, { "helvetica.font", 24, 0 }, { "helvetica.font", 24, 1 } };
static const UWORD colours[] = { 0xfa0, 0x0ff, 0xff0, 0x0f0, 0xf0f };

static struct row { struct BitMap *bm; LONG at, end; int speed, wait, drawn; } rows[MAXROWS];   /* at, end, speed: q * 256 */
static struct strip strips[MAXROWS];
static struct look look;
static struct TextFont *font;
static struct Screen *scr;
static struct Window *win;
static struct View *oldview;
static UWORD *lists[2], *nosprite;
static int nrows, which, ours, speed = 4;     /* speed: 4 = normal */
static ULONG seed;

static int rnd(int n) { seed = seed * 1103515245 + 12345; return (seed >> 16 & 0x7fff) % n; }

/* The reader: a process of its own. It fills the news that is not in use and sets fresh; only the picture changes over (cur). */
static struct news news[2];
static volatile int cur, fresh, tries, offline, quit, readerdone;
static char when[16];
static const char *volatile problem;
static struct Task *maintask;
static struct Process *readerproc;
static BYTE readersig = -1;

static void reader(void)
{
    static struct news in;
    int failed = 0, i, changed;
    while (!quit) {
        const char *wrong = getnews(&in, &quit);
        if (quit) break;
        if (!wrong) {
            failed = 0; offline = 0;
            Forbid(); strcpy(when, in.when); Permit();
            if (!fresh) {
                struct news *now = &news[cur];
                changed = now->n != in.n;
                for (i = 0; i < in.n && !changed; i++) changed = strcmp(now->line[i], in.line[i]) != 0;
                if (changed) {
                    CopyMem(&in, &news[cur ^ 1], sizeof in);
                    asm volatile("" : : : "memory");   /* all of it must be written before fresh is */
                    fresh = 1;
                }
            }
        } else { problem = wrong; if (++failed > 1) offline = 1; }
        tries++;
        for (i = 0; i < (failed ? 60 : 15 * 60) && !quit; i++) Delay(50);
    }
    Forbid();                                          /* until this process is gone: the program may be freed after it */
    readerdone = 1;
    Signal(maintask, 1L << readersig);
}

/* The next line to show. */
static const char *pick(UWORD *colour)
{
    static char line[120];
    static int next, since;
    struct news *w;
    if (fresh) { cur ^= 1; next = 0; fresh = 0; }
    w = &news[cur];
    *colour = 0xf55;
    if (!w->n) {
        if (!tries) return "Getting the news from the BBC";
        strcpy(line, "No news yet: "); strcat(line, problem);
        return line;
    }
    if (!offline) since = 0;
    else if (since++ % 8 == 0) {
        strcpy(line, "OFFLINE: this is the news of ");
        Forbid(); strcat(line, when); Permit();
        return line;
    }
    if (next == 0) {
        next = 1; *colour = 0xfff;
        strcpy(line, "BBC News, ");
        Forbid(); strcat(line, when); Permit();
        return line;
    }
    *colour = colours[rnd(5)];
    { const char *t = w->line[next - 1]; if (++next > w->n) next = 0; return t; }
}

/* Our own copper list on the screen, and the system's back again. */
static void take(void)
{
    if (ours) return;
    oldview = GfxBase->ActiView;
    LoadView(NULL); WaitTOF(); WaitTOF();
    custom.cop1lc = (ULONG)lists[which];
    ours = 1;
}
static void give(void)
{
    if (!ours) return;
    custom.cop1lc = (ULONG)GfxBase->copinit;
    if (!GfxBase->ActiView) LoadView(oldview);
    WaitTOF(); WaitTOF();
    ours = 0;
}

static void freerows(void)
{
    int i;
    WaitBlit();
    for (i = 0; i < MAXROWS; i++) if (rows[i].bm) { FreeBitMap(rows[i].bm); rows[i].bm = NULL; }
    if (font) { CloseFont(font); font = NULL; }
    nrows = 0;
}

static void restart(int i, int wait)          /* the row is empty now; draw() fills it when the wait is nearly over */
{
    rows[i].at = (LONG)HIDDEN << 8; rows[i].wait = wait; rows[i].drawn = 0;
    strips[i].q = HIDDEN;
}

static void draw(int i)
{
    static struct RastPort rp;
    static struct TextExtent te;
    UWORD colour;
    const char *t = pick(&colour);
    int lead = look.wide ? 352 : 704, n = strlen(t);
    InitRastPort(&rp); rp.BitMap = rows[i].bm;
    SetFont(&rp, font); SetRast(&rp, 0); SetAPen(&rp, 1); SetDrMd(&rp, JAM1);
    n = TextFit(&rp, t, n, &te, NULL, 1, PIXELS - 2 * lead - 32, look.height);
    Move(&rp, lead, font->tf_Baseline); Text(&rp, t, n);
    WaitBlit();
    rows[i].end = (LONG)(lead + TextLength(&rp, t, n) + 8) * UNIT(&look) << 8;
    rows[i].speed = 300 + rnd(450);
    strips[i].colour = colour;
    rows[i].drawn = 1;
}

static int makerows(int size)
{
    struct TextAttr ta = { 0 };
    int i, pitch, top;
    ta.ta_Name = (STRPTR)sizes[size].font; ta.ta_YSize = sizes[size].size;
    font = OpenDiskFont(&ta);
    if (font && font->tf_YSize > 32) { CloseFont(font); font = NULL; }
    if (!font) { ta.ta_Name = (STRPTR)"topaz.font"; ta.ta_YSize = 8; font = OpenFont(&ta); }
    if (!font) return 0;
    look.wide = sizes[size].wide; look.height = font->tf_YSize;
    pitch = look.height + (look.height > 20 ? 4 : 3);
    nrows = (look.lines - 4) / pitch; if (nrows > MAXROWS) nrows = MAXROWS;
    top = (look.lines - nrows * pitch) / 2 + 1;
    for (i = 0; i < nrows; i++) {
        if (!(rows[i].bm = AllocBitMap(PIXELS, look.height, 1, BMF_CLEAR | BMF_DISPLAYABLE, NULL))) return 0;
        strips[i].plane = (ULONG)rows[i].bm->Planes[0];
        strips[i].bytes = rows[i].bm->BytesPerRow;
        strips[i].y = top + i * pitch;
        strips[i].colour = 0;
        restart(i, 5 + i * 2 + rnd(100));
    }
    return 1;
}

static void showlist(void)                    /* fill the list that is not on the screen; it is shown from the next picture on */
{
    which ^= 1;
    makelist(lists[which], &look, strips, nrows, (ULONG)nosprite, 0x111);
    if (ours) custom.cop1lc = (ULONG)lists[which];
}

static const char *run(void)
{
    struct IntuiMessage *m;
    ULONG last;
    int i, paused = 0, stop = 0, size = 1, want = -1, front, waited = 0;

    look.lines = GfxBase->DisplayFlags & PAL ? 256 : 200;
    look.fine = (GfxBase->ChipRevBits0 & GFXF_AA_LISA) != 0;
    seed = GfxBase->VBCounter;
    lists[0] = AllocMem(LISTWORDS * 2, MEMF_CHIP | MEMF_CLEAR);
    lists[1] = AllocMem(LISTWORDS * 2, MEMF_CHIP | MEMF_CLEAR);
    nosprite = AllocMem(32, MEMF_CHIP | MEMF_CLEAR);
    if (!lists[0] || !lists[1] || !nosprite || !makerows(size)) return "Not enough chip memory.";

    /* An empty screen: it takes the keys, and left Amiga + M still goes to the Workbench. */
    scr = OpenScreenTags(NULL, SA_DisplayID, (look.lines == 256 ? PAL_MONITOR_ID : NTSC_MONITOR_ID) | HIRES_KEY,
        SA_Width, 640, SA_Height, look.lines, SA_Depth, 1, SA_Quiet, TRUE, SA_ShowTitle, FALSE,
        SA_Type, CUSTOMSCREEN, SA_Title, (ULONG)"NewsScroller", TAG_DONE);
    if (!scr) return "The screen did not open.";
    win = OpenWindowTags(NULL, WA_CustomScreen, (ULONG)scr, WA_Left, 0, WA_Top, 0, WA_Width, 640, WA_Height, look.lines,
        WA_Borderless, TRUE, WA_Backdrop, TRUE, WA_Activate, TRUE, WA_RMBTrap, TRUE,
        WA_IDCMP, IDCMP_VANILLAKEY, TAG_DONE);
    if (!win) return "The window did not open.";

    maintask = FindTask(NULL);
    if ((readersig = AllocSignal(-1)) < 0) return "No signal is free.";
    if (!(readerproc = CreateNewProcTags(NP_Entry, (ULONG)reader, NP_Name, (ULONG)"NewsScroller reader", NP_StackSize, 40000,
        NP_WindowPtr, (ULONG)-1, NP_Priority, -1, TAG_DONE))) { FreeSignal(readersig); readersig = -1; return "The reader did not start."; }

    showlist();
    last = GfxBase->VBCounter;
    while (!stop) {
        int passed, one = 0;
        WaitTOF();
        front = IntuitionBase->FirstScreen == scr;
        if (front && !ours) { take(); last = GfxBase->VBCounter; }
        if (!front && ours) give();
        while ((m = (struct IntuiMessage *)GetMsg(win->UserPort))) {
            int key = m->Class == IDCMP_VANILLAKEY ? m->Code : 0;
            ReplyMsg((struct Message *)m);
            if (key == 27) stop = 1;
            if (key == ' ') paused = !paused;
            if (key >= '1' && key <= '3') want = key - '1';
            if ((key == '+' || key == '=') && speed < 12) speed++;
            if (key == '-' && speed > 1) speed--;
        }
        if (SetSignal(0, SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C) stop = 1;
        if (stop) break;
        if (want >= 0 && want != size) {
            int ok;
            nrows = 0; showlist(); WaitTOF(); WaitTOF(); WaitTOF();      /* nothing shows the old rows any more */
            freerows(); size = want; ok = makerows(size);
            if (!ok) return "Not enough chip memory.";
            last = GfxBase->VBCounter;
        }
        want = -1;
        passed = GfxBase->VBCounter - last; last += passed;
        if (passed > 5) passed = 5;
        if (!front || paused) continue;
        for (i = 0; i < nrows; i++) {
            struct row *r = &rows[i];
            if (r->wait > 0) { r->wait -= passed; continue; }
            if (!r->drawn) continue;
            r->at += (LONG)r->speed * speed / 4 * passed;
            if (r->at >= r->end) restart(i, 10 + rnd(100));
            else strips[i].q = r->at >> 8;
        }
        showlist();
        if (waited < 250) waited += passed;
        for (i = 0; i < nrows && !one; i++) {                              /* at most one new headline in a picture */
            if (!fresh && !news[cur].n && (i || (!tries && waited < 250))) break;     /* no news: only one row says so */
            if (rows[i].wait <= 0 && !rows[i].drawn) { draw(i); one = 1; }
        }
    }
    return NULL;
}

int main(void)
{
    const char *wrong = "This needs Workbench 3.0 or newer.";
    struct Process *me = (struct Process *)FindTask(NULL);
    APTR oldwin = me->pr_WindowPtr;
    BYTE pri;
    IntuitionBase = (struct IntuitionBase *)OpenLibrary("intuition.library", 39);
    GfxBase = (struct GfxBase *)OpenLibrary("graphics.library", 39);
    DiskfontBase = OpenLibrary("diskfont.library", 36);
    if (IntuitionBase && GfxBase && DiskfontBase) {
        me->pr_WindowPtr = (APTR)-1;                                       /* no questions behind our picture */
        pri = SetTaskPri((struct Task *)me, 5);
        wrong = run();
        give();
        SetTaskPri((struct Task *)me, pri);
        if (win) CloseWindow(win);
        if (scr) CloseScreen(scr);
        freerows();
        quit = 1;                                                          /* the screen is back; now wait for the reader */
        if (readersig >= 0) {
            Forbid();
            if (!readerdone) Signal((struct Task *)readerproc, SIGBREAKF_CTRL_C);    /* stops its waiting for the network */
            Permit();
            while (!readerdone) Wait(1L << readersig);
            FreeSignal(readersig);
        }
        me->pr_WindowPtr = oldwin;
        if (lists[0]) FreeMem(lists[0], LISTWORDS * 2);
        if (lists[1]) FreeMem(lists[1], LISTWORDS * 2);
        if (nosprite) FreeMem(nosprite, 32);
    }
    if (wrong && IntuitionBase) {
        struct EasyStruct es = { sizeof es, 0, (STRPTR)"NewsScroller", (STRPTR)"%s", (STRPTR)"OK" };
        EasyRequest(NULL, &es, NULL, (ULONG)wrong);
    }
    if (DiskfontBase) CloseLibrary(DiskfontBase);
    if (GfxBase) CloseLibrary((struct Library *)GfxBase);
    if (IntuitionBase) CloseLibrary((struct Library *)IntuitionBase);
    return wrong ? 20 : 0;
}
