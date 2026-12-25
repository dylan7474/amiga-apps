/* Opencode: a terminal window for opencode, which runs in a container.     OpencodeApp [host] [port]
   The other end is opencode-link, reached through an SSH tunnel; the lines between them are explained there.
   Text is kept as whole lines and wrapped here, so it fits any window and any font size.
   The lists (chats, models, projects, programs) are shown inside the same window. */
#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <intuition/intuition.h>
#include <intuition/gadgetclass.h>
#include <intuition/icclass.h>
#include <libraries/gadtools.h>
#include <libraries/asl.h>
#include <graphics/gfxmacros.h>
#include <devices/inputevent.h>
#include <devices/timer.h>
#include <dos/dostags.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/gadtools.h>
#include <proto/diskfont.h>
#include <proto/keymap.h>
#include <proto/asl.h>
#include <libraries/iffparse.h>
#include <proto/iffparse.h>
#include <clib/alib_protos.h>
#include <sys/types.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <proto/bsdsocket.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#define MAXLINES 3000
#define MAXROWS  12000
#define INMAX    12000
#define INROWS   6
#define HIST     20
#define MARGIN   4
#define DARK(i)  ((i) == P_BG || (i) == P_YOUBG || (i) == P_CODEBG || (i) == P_BAR || (i) == P_BTNTEXT)
#define PREFS    "ENVARC:Opencode.prefs"
#define MAXITEMS 600
#define RUNOUT   "T:opencode.out"
#define BOLD 2
#define CODE 3
#define NL 1                                    /* a new line inside what is typed; shown as a paragraph sign */
#define IDCMP_ALWAYS (IDCMP_CLOSEWINDOW | IDCMP_NEWSIZE | IDCMP_RAWKEY | IDCMP_MENUPICK | IDCMP_MOUSEBUTTONS | IDCMP_IDCMPUPDATE)

struct Library *SocketBase, *GadToolsBase, *DiskfontBase, *AslBase, *KeymapBase, *IFFParseBase;
unsigned long __stack = 32768;

struct Line { UWORD len; UBYTE style; char text[1]; };
struct Row  { UWORD line, start, len; UBYTE indent; };
static struct Line *lines[MAXLINES];
static struct Row rows[MAXROWS];
static LONG nlines, nrows, top;
static BOOL prov, follow = TRUE;                /* prov: the last line is still being written */

static struct Window *win;
static struct Screen *scr;
static APTR vi;
static struct Menu *menu;
static struct Gadget *prop;
static struct TextFont *font;
static char fontname[64] = "courier.font";
static struct TextAttr ta = { (STRPTR)fontname, 13, 0, 0 };
static LONG wx = -1, wy, ww, wh;
static LONG x0, y0, cw, ch, base, cols = 80, vis, barY, barH, inY, inRows = 1, areaW, x1, y1;
static BOOL dText, dBar, dIn, dAll;
enum { P_BG, P_TEXT, P_DIM, P_YOU, P_YOUBG, P_CODE, P_CODEBG, P_HEAD, P_ERR, P_BAR, P_BARTEXT, P_BTN, P_BTNTEXT, NPENS };
static const ULONG rgb[NPENS] = { 0x000000, 0xFFFFFF, 0xA8A8A8, 0x90D8FF, 0x10242E, 0xFFD890, 0x242424, 0xFFFF90, 0xFF9080, 0x303C48, 0xFFFFFF, 0xD0D0D0, 0x000000 };
static LONG pen[NPENS], mine[NPENS];           /* mine: to give back */
static BOOL got[NPENS];

static char in[INMAX + 1], hist[HIST][256];
static LONG inLen, cur, nhist, hpos;
static char status[120] = "Not connected yet", question[80], title[100] = "opencode", right[120];
static BOOL busy, asking, twoway, quit, online;      /* twoway: a question with only Yes and No */
static ULONG began;                             /* when the model started on it */
static LONG btnX[3][2];
static const char *btn[3] = { "Yes", "Always", "No" };

static LONG s = -1;
static const char *host = "127.0.0.1";
static LONG port = 7476;
static UBYTE net[4096];
static char lbuf[4096];
static LONG lfill;

/* ---- the lists ---- */
static char *items[MAXITEMS];                   /* as they came; shown[] are those that fit what is typed */
static WORD shown[MAXITEMS];
static LONG nitems, nshown, lsel, ltop, findLen;
static char list, wanted, find[40];             /* list: which one is on the screen: o m p r, or 0 */
static ULONG lsec, lmic;

/* ---- a program that opencode or the user runs ---- */
static struct { LONG n, code; char dir[256], cmd[700]; } job;
static volatile BOOL running;
static struct Task *me;
static LONG jobSig = -1;

/* ---- what is selected with the mouse: from one letter of a line to another; the end can lie before the start ---- */
struct Pos { LONG line, at; };
static struct Pos sa, sb;
static BOOL sel, drag, held;                    /* held: go on following the text when the selection is gone */
static LONG mx, my;
static BOOL before(struct Pos *a, struct Pos *b) { return a->line < b->line || (a->line == b->line && a->at < b->at); }
static void nosel(void) { if (sel) dText = TRUE; sel = FALSE; if (held && !drag) follow = TRUE; held = FALSE; }

/* ---- lines and rows ---- */
static void addrow(LONG l, LONG st, LONG len, LONG ind)
{
    if (nrows >= MAXROWS) return;
    rows[nrows].line = l; rows[nrows].start = st; rows[nrows].len = len; rows[nrows].indent = ind; nrows++;
}

static void wrap(LONG l)
{
    struct Line *p = lines[l];
    BOOL hard = p->style == 'c';
    LONG i, st = 0, n = 0, sp = -1, hang = 0, ind = 0;
    if (p->style == 'n') {                      /* what follows a "* " or "1. " lines up under its text */
        while (hang < p->len && p->text[hang] == ' ') hang++;
        i = hang; while (i < p->len && p->text[i] >= '0' && p->text[i] <= '9') i++;
        if (i > hang && i + 1 < p->len && p->text[i] == '.' && p->text[i + 1] == ' ') hang = i + 2;
        else if (hang + 1 < p->len && p->text[hang] == '*' && p->text[hang + 1] == ' ') hang += 2;
        if (hang > cols / 2) hang = 0;
    }
    for (i = 0; i < p->len; i++) {
        char c = p->text[i];
        if (c == BOLD || c == CODE) continue;
        if (c == ' ') sp = i;
        if (n >= cols - ind) {
            LONG cut = i;
            if (c == ' ' && !hard) cut = i;
            else if (!hard && sp > st) cut = sp;
            addrow(l, st, cut - st, ind);
            st = cut; if (!hard && p->text[st] == ' ') st++;
            i = st - 1; n = 0; sp = -1; ind = hang;
            continue;
        }
        n++;
    }
    addrow(l, st, p->len - st, ind);
}

static void wrapall(void)
{
    LONG i; nrows = 0;
    for (i = 0; i < nlines; i++) wrap(i);
}

static void dropline(void)                      /* takes the last line away */
{
    if (!nlines) return;
    if (sa.line >= nlines - 1 || sb.line >= nlines - 1) { nosel(); drag = FALSE; }
    nlines--; FreeVec(lines[nlines]);
    while (nrows && rows[nrows - 1].line == nlines) nrows--;
}

static void addline(UBYTE style, const char *t, LONG len, BOOL isprov)
{
    struct Line *p;
    if (prov) dropline();
    prov = isprov;
    if (nlines == MAXLINES || nrows > MAXROWS - 300) {
        LONG i, k = nlines / 4;
        nosel(); drag = FALSE;
        for (i = 0; i < k; i++) FreeVec(lines[i]);
        memmove(lines, lines + k, (nlines - k) * sizeof(lines[0])); nlines -= k;
        i = nrows; wrapall(); top -= i - nrows; if (top < 0) top = 0;
    }
    if (!(p = AllocVec(sizeof(*p) + len, MEMF_ANY))) return;
    p->len = len; p->style = style; memcpy(p->text, t, len); p->text[len] = 0;
    lines[nlines++] = p; wrap(nlines - 1); dText = TRUE;
}

static void clearpage(void) { sel = drag = held = FALSE; prov = FALSE; while (nlines) { nlines--; FreeVec(lines[nlines]); } nrows = 0; top = 0; follow = TRUE; dText = TRUE; }

/* ---- drawing ---- */
static void box(LONG x, LONG y, LONG xx, LONG yy, LONG p) { if (xx >= x && yy >= y) { SetAPen(win->RPort, pen[p]); SetDrMd(win->RPort, JAM1); RectFill(win->RPort, x, y, xx, yy); } }

static void setprop(void)
{
    LONG all = list ? nshown : nrows;
    SetGadgetAttrs(prop, win, NULL, PGA_Total, all ? all : 1, PGA_Visible, vis, PGA_Top, list ? ltop : top, TAG_DONE);
}

static void drawrow(LONG n)
{
    struct RastPort *rp = win->RPort;
    static char out[260];
    LONG y = y0 + n * ch, r = top + n, used = 0, i, k, fg = P_TEXT, bg = P_BG, from = 0, to = 0;
    Move(rp, x0, y + base);
    if (r < nrows) {
        struct Row *q = &rows[r];
        struct Line *p = lines[q->line];
        BOOL b = FALSE, c = FALSE, allbold = FALSE;
        switch (p->style) {
        case 'h': fg = P_HEAD; allbold = TRUE; break;
        case 'c': fg = P_CODE; bg = P_CODEBG; break;
        case 'u': fg = P_YOU; bg = P_YOUBG; break;
        case 't': case 'i': fg = P_DIM; break;
        case 'e': fg = P_ERR; break;
        case '+': allbold = TRUE; break;          /* added: bold white; taken away: grey. The sign says it too */
        case '-': fg = P_DIM; break;
        }
        if (sel) {                              /* the selected part of this line */
            struct Pos *a = before(&sa, &sb) ? &sa : &sb, *z = a == &sa ? &sb : &sa;
            if (q->line >= a->line && q->line <= z->line) { from = q->line == a->line ? a->at : 0; to = q->line == z->line ? z->at : 32767; }
        }
        for (i = 0; i < q->start; i++) { if (p->text[i] == BOLD) b = !b; if (p->text[i] == CODE) c = !c; }
        SetSoftStyle(rp, 0, FSF_BOLD);
        if (q->indent) { memset(out, ' ', q->indent); SetABPenDrMd(rp, pen[fg], pen[bg], JAM2); Text(rp, out, q->indent); used = q->indent; }
        for (i = 0; i < q->len; ) {
            BOOL on = q->start + i >= from && q->start + i < to;
            for (k = 0; i < q->len && k < 250 && on == (q->start + i >= from && q->start + i < to) && p->text[q->start + i] != BOLD && p->text[q->start + i] != CODE; i++) out[k++] = p->text[q->start + i];
            if (k) {
                SetSoftStyle(rp, b || allbold ? FSF_BOLD : 0, FSF_BOLD);
                SetABPenDrMd(rp, pen[on ? P_BG : c ? P_CODE : fg], pen[on ? P_TEXT : c ? P_CODEBG : bg], JAM2);
                Text(rp, out, k); used += k;
            }
            if (i < q->len) { if (p->text[q->start + i] == BOLD) b = !b; else if (p->text[q->start + i] == CODE) c = !c; else continue; i++; }     /* a mark, or the edge of the selection */
        }
        SetSoftStyle(rp, 0, FSF_BOLD);
    }
    box(x0 + used * cw, y, x1, y + ch - 1, bg);
    box(x0, y + ch - 1, x1, y + ch - 1, bg);           /* the gap between two lines */
}

static void drawlist(void)
{
    struct RastPort *rp = win->RPort; LONG i, n, y, room = cols;
    if (lsel >= nshown) lsel = nshown - 1;
    if (lsel < 0) lsel = 0;
    if (ltop > nshown - vis) ltop = nshown - vis;
    if (ltop < 0) ltop = 0;
    for (i = 0; i < vis; i++) {
        BOOL on = ltop + i == lsel && nshown; const char *t = ltop + i < nshown ? items[shown[ltop + i]] : "";
        LONG fg = on ? P_BG : !strncmp(t, "PAID", 4) ? P_CODE : P_TEXT, bg = on ? P_TEXT : P_BG;
        y = y0 + i * ch; n = strlen(t); if (n > room - 2) n = room - 2;
        box(x0, y, x1, y + ch - 1, bg);
        if (n > 0) { SetSoftStyle(rp, 0, FSF_BOLD); SetABPenDrMd(rp, pen[fg], pen[bg], JAM2); Move(rp, x0 + cw, y + base); Text(rp, (STRPTR)t, n); }
    }
    box(x0, y0 + vis * ch, x1, barY - 1, P_BG);
    setprop();
}

static void drawtext(void)
{
    LONG i;
    if (list) { drawlist(); return; }
    if (follow || top > nrows - vis) top = nrows - vis;
    if (top < 0) top = 0;
    for (i = 0; i < vis; i++) drawrow(i);
    box(x0, y0 + vis * ch, x1, barY - 1, P_BG);
    setprop();
}

static void put(LONG x, LONG y, const char *t, LONG n, LONG fg, LONG bg)
{
    LONG room = (x1 - x + 1) / cw; if (n > room) n = room;
    if (n <= 0) return;
    SetABPenDrMd(win->RPort, pen[fg], pen[bg], JAM2); Move(win->RPort, x, y + base); Text(win->RPort, (STRPTR)t, n);
}

static void drawbar(void)
{
    LONG x = x0, i;
    box(win->BorderLeft, barY, x1, barY + barH - 1, P_BAR);
    if (asking) {
        put(x, barY + 3, question, strlen(question), P_BARTEXT, P_BAR); x += (strlen(question) + 1) * cw;
        for (i = 0; i < 3; i++) {
            LONG w;
            if (twoway && i == 1) { btnX[i][0] = btnX[i][1] = -1; continue; }
            w = (strlen(btn[i]) + 2) * cw;
            box(x, barY + 1, x + w - 1, barY + barH - 2, P_BTN);
            put(x + cw, barY + 3, btn[i], strlen(btn[i]), P_BTNTEXT, P_BTN);
            btnX[i][0] = x; btnX[i][1] = x + w - 1; x += w + cw;
        }
    } else if (list) {
        const char *t = list == 'm' ? "Models" : list == 'p' ? "Projects" : list == 'r' ? "Run a program" : "Chats";
        static char b[160];
        sprintf(b, "%s: %d   Type to find, Return chooses, Esc goes back", t, (int)nshown); put(x, barY + 3, b, strlen(b), P_BARTEXT, P_BAR);
    } else {
        LONG n = strlen(status), k = strlen(right);
        put(x, barY + 3, status, n, P_BARTEXT, P_BAR);
        if (k && n + 2 + k <= cols) put(x0 + (cols - k) * cw, barY + 3, right, k, P_BARTEXT, P_BAR);
    }
}

static LONG inneed(void) { LONG n = (inLen + 2) / cols + 1; return n > INROWS ? INROWS : n; }

static void drawin(void)                        /* "> " and then the text, cut at the window's edge */
{
    LONG first = (cur + 2) / cols - inRows + 1, i, k;
    static char row[260];
    if (list) {
        for (i = 0; i < inRows; i++) box(x0, inY + i * ch, x1, inY + (i + 1) * ch - 1, P_BG);
        sprintf(row, "Find: %s", find); put(x0, inY, row, strlen(row), P_TEXT, P_BG); put(x0 + strlen(row) * cw, inY, " ", 1, P_BG, P_HEAD);
        return;
    }
    if (first < 0) first = 0;
    for (i = 0; i < inRows; i++) {
        LONG a = (first + i) * cols - 2, n = 0;
        for (k = 0; k < cols && k < 256; k++, a++) row[n++] = a == -2 ? '>' : a < 0 || a >= inLen ? ' ' : in[a] == NL ? (char)0xB6 : in[a];
        put(x0, inY + i * ch, row, n, P_TEXT, P_BG);
        box(x0 + n * cw, inY + i * ch, x1, inY + (i + 1) * ch - 1, P_BG);
        box(x0, inY + (i + 1) * ch - 1, x1, inY + (i + 1) * ch - 1, P_BG);
    }
    k = cur + 2 - first * cols;
    put(x0 + k % cols * cw, inY + k / cols * ch, cur >= inLen ? " " : in[cur] == NL ? "\xB6" : &in[cur], 1, P_BG, P_HEAD);
}

static void sendline(char c, const char *t, LONG n)
{
    static char b[INMAX + 8];
    LONG o = 0, k;
    if (s < 0) return;
    b[0] = c; memcpy(b + 1, t, n); b[n + 1] = '\n'; n += 2;
    while (o < n && (k = send(s, b + o, n - o, 0)) > 0) o += k;
}

static void layout(BOOL rewrap)
{
    LONG old = cols; char t[12];
    LONG keep = nrows && top < nrows ? rows[top].line : 0, i;
    cw = font->tf_XSize; ch = font->tf_YSize + 1; base = font->tf_Baseline;
    SetFont(win->RPort, font);
    x0 = win->BorderLeft + MARGIN; x1 = win->Width - win->BorderRight - 1; y0 = win->BorderTop; y1 = win->Height - win->BorderBottom - 1;
    areaW = x1 - x0 + 1; cols = areaW / cw; if (cols > 250) cols = 250; if (cols < 8) cols = 8;
    inRows = inneed(); barH = ch + 5;
    inY = y1 - inRows * ch; barY = inY - barH - 1; vis = (barY - y0) / ch; if (vis < 1) vis = 1;
    if (rewrap || cols != old) {
        wrapall();
        if (!follow) for (i = 0; i < nrows; i++) if (rows[i].line >= keep) { top = i; break; }
    }
    if (cols != old) { sprintf(t, "%d", (int)cols); sendline('C', t, strlen(t)); }
    dAll = TRUE;
}

static void redraw(void)
{
    if (inneed() != inRows) layout(FALSE);
    if (dAll) { box(win->BorderLeft, y0, x0 - 1, y1, P_BG); box(x0, barY + barH, x1, y1, P_BG); dText = dBar = dIn = TRUE; dAll = FALSE; }
    if (dText) drawtext();
    if (dBar) drawbar();
    if (dIn) drawin();
    dText = dBar = dIn = FALSE;
}

static void scroll(LONG t)
{
    if (list) { if (t > nshown - vis) t = nshown - vis; if (t < 0) t = 0; if (t != ltop) { ltop = t; dText = TRUE; } return; }
    if (t > nrows - vis) t = nrows - vis;
    if (t < 0) t = 0;
    follow = t >= nrows - vis; if (!drag) held = FALSE;
    if (t != top) { top = t; dText = TRUE; }
}

/* ---- settings ---- */
static void loadprefs(void)
{
    BPTR f = Open(PREFS, MODE_OLDFILE); char b[100]; LONG n;
    if (!f) return;
    if (FGets(f, b, 60)) { n = strlen(b); if (n && b[n - 1] == '\n') b[n - 1] = 0; strcpy(fontname, b); }
    if (FGets(f, b, 99)) { n = atoi(b); if (n >= 5 && n <= 60) ta.ta_YSize = n; }
    if (FGets(f, b, 99)) sscanf(b, "%d %d %d %d", (int *)&wx, (int *)&wy, (int *)&ww, (int *)&wh);
    Close(f);
}

static void saveprefs(void)
{
    BPTR f = Open(PREFS, MODE_NEWFILE);
    if (!f) return;
    FPrintf(f, "%s\n%ld\n%ld %ld %ld %ld\n", (LONG)fontname, (LONG)ta.ta_YSize, (LONG)win->LeftEdge, (LONG)win->TopEdge, (LONG)win->Width, (LONG)win->Height);
    Close(f);
}

static BOOL newfont(const char *name, LONG size)
{
    struct TextAttr a = { (STRPTR)name, size, 0, 0 };
    struct TextFont *f = OpenDiskFont(&a);
    if (!f) { strcpy(status, "That font could not be opened"); dBar = TRUE; return FALSE; }
    if (f->tf_Flags & FPF_PROPORTIONAL) { CloseFont(f); strcpy(status, "Please choose a font with letters of equal width"); dBar = TRUE; return FALSE; }
    if (font) CloseFont(font);
    font = f; if (name != fontname) strcpy(fontname, name);
    ta.ta_YSize = size;
    return TRUE;
}

static void askfont(void)
{
    struct FontRequester *r;
    if (!AslBase) return;
    r = AllocAslRequestTags(ASL_FontRequest, ASLFO_Window, win, ASLFO_TitleText, "Font for Opencode", ASLFO_InitialName, fontname,
        ASLFO_InitialSize, ta.ta_YSize, ASLFO_FixedWidthOnly, TRUE, ASLFO_MinHeight, 6, ASLFO_MaxHeight, 48, TAG_DONE);
    if (!r) return;
    if (AslRequest(r, NULL) && strlen(r->fo_Attr.ta_Name) < 60 && newfont(r->fo_Attr.ta_Name, r->fo_Attr.ta_YSize)) { layout(TRUE); saveprefs(); }
    FreeAslRequest(r);
}

/* ---- choosing from a list ---- */
static void freeitems(void) { while (nitems) FreeVec(items[--nitems]); nshown = 0; }

static char low(char c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

static void filter(void)                        /* capitals and small letters are the same */
{
    LONG i, k, n;
    nshown = 0;
    for (i = 0; i < nitems; i++) {
        const char *t = items[i];
        n = strlen(t) - findLen;
        for (k = 0; k <= n; k++) {
            LONG j = 0; while (j < findLen && low(t[k + j]) == low(find[j])) j++;
            if (j == findLen) { shown[nshown++] = i; break; }
        }
    }
    lsel = ltop = 0; dText = dBar = dIn = TRUE;
}

static void openlist(char k) { list = k; findLen = 0; find[0] = 0; filter(); }
static void closelist(void) { if (list) { list = 0; freeitems(); dText = dBar = dIn = TRUE; } }

static void wantlist(char k)
{
    if (s < 0) { strcpy(status, "Not connected"); dBar = TRUE; return; }
    if (busy && k != 'r') { strcpy(status, "The model is still working. Esc stops it."); dBar = TRUE; return; }
    if (running && k == 'r') { strcpy(status, "The other program is still running"); dBar = TRUE; return; }
    closelist(); freeitems(); wanted = k; strcpy(status, "Reading the list..."); dBar = TRUE; sendline('G', &k, 1);
}

static void pick(void)
{
    char t[12];
    if (!nshown) return;
    sprintf(t, "%c%d", list, (int)shown[lsel]); closelist(); sendline('O', t, strlen(t)); follow = TRUE; strcpy(status, busy ? "Working..." : "One moment..."); dBar = TRUE;
}

static void lmove(LONG by)
{
    lsel += by; if (lsel >= nshown) lsel = nshown - 1;
    if (lsel < 0) lsel = 0;
    if (lsel < ltop) ltop = lsel;
    if (lsel >= ltop + vis) ltop = lsel - vis + 1;
    dText = TRUE;
}

/* ---- running a program: a process of its own, so this window goes on working ---- */
static void runner(void)
{
    BPTR d = Lock((STRPTR)job.dir, SHARED_LOCK), old, in, out;
    job.code = -1;
    if (d) {
        old = CurrentDir(d); in = Open((STRPTR)"NIL:", MODE_OLDFILE); out = Open((STRPTR)RUNOUT, MODE_NEWFILE);
        if (in && out) job.code = SystemTags((STRPTR)job.cmd, SYS_Input, in, SYS_Output, out, NP_StackSize, 32768, TAG_DONE);
        if (in) Close(in);
        if (out) Close(out);
        CurrentDir(old); UnLock(d);
    } else job.code = -2;
    Forbid(); Signal(me, 1UL << jobSig);         /* no other task runs until this one is gone */
}

static void startjob(char *t)                    /* number, 1, directory, 1, command */
{
    char *d = strchr(t, 1), *c = d ? strchr(d + 1, 1) : NULL;
    if (!c || c - d > 250 || strlen(c + 1) > 690 || running) { sendline('q', "20", 2); return; }
    *c = 0; job.n = atoi(t); strcpy(job.dir, d + 1); strcpy(job.cmd, c + 1);
    DeleteFile((STRPTR)RUNOUT); running = TRUE;
    if (!CreateNewProcTags(NP_Entry, (ULONG)runner, NP_Name, (ULONG)"Opencode runs a program", NP_StackSize, 16384, NP_WindowPtr, -1, TAG_DONE)) { running = FALSE; sendline('q', "20", 2); }
}

static void sendall(const char *b, LONG n) { LONG o = 0, k; while (s >= 0 && o < n && (k = send(s, (APTR)(b + o), n - o, 0)) > 0) o += k; }

static void jobdone(void)                       /* all it printed goes in one piece: "r" before each line, then "q" and the code */
{
    static char b[400], all[12000]; LONG n = 0, i; BPTR f;
    if (job.code == -2) n = sprintf(all, "rThe drawer was not found on this Amiga. Is the Phobos drive there?\n");
    else if (job.code == -1) n = sprintf(all, "rIt could not be started.\n");
    if ((f = Open((STRPTR)RUNOUT, MODE_OLDFILE))) {
        while (n < (LONG)sizeof(all) - 450 && FGets(f, (STRPTR)b, sizeof(b))) {
            all[n++] = 'r';
            for (i = 0; b[i]; i++) if ((UBYTE)b[i] >= 32 || b[i] == 9) all[n++] = b[i] == 9 ? ' ' : b[i];
            all[n++] = '\n';
        }
        Close(f); DeleteFile((STRPTR)RUNOUT);
    }
    n += sprintf(all + n, "q%d\n", (int)(job.code < 0 ? 20 : job.code)); running = FALSE; sendall(all, n);
}

/* ---- the network ---- */
static void settitle(const char *t) { sprintf(title, "opencode: %.80s", t); SetWindowTitles(win, title, (STRPTR)~0); }

static void setin(const char *t);

static ULONG now(void) { ULONG a, b; CurrentTime(&a, &b); return a; }
static void call(void) { if (!(win->Flags & WFLG_WINDOWACTIVE)) DisplayBeep(NULL); }      /* only when the user is busy elsewhere; NULL = every screen */

static void got_line(char *t, LONG n)
{
    switch (t[0]) {
    case 'L': if (n >= 2) addline(t[1], t + 2, n - 2, FALSE); break;
    case 'P': if (n >= 2) addline(t[1], t + 2, n - 2, TRUE); break;
    case 'S': sprintf(status, "%.70s   (Esc stops)", t + 1); dBar = TRUE; break;
    case 'R': if (busy && now() - began >= 5) call(); busy = asking = FALSE; strcpy(status, "Ready"); dBar = TRUE; break;
    case 'Q': case 'U': sprintf(question, "%.70s", t + 1); asking = TRUE; twoway = t[0] == 'U'; closelist(); dBar = TRUE; call(); break;
    case 'K': asking = FALSE; dBar = TRUE; break;
    case 'B': clearpage(); break;
    case 'T': settitle(t + 1); break;
    case 'V': sprintf(right, "%.110s", t + 1); dBar = TRUE; break;
    case 'F': closelist(); setin(t + 1); break;
    case 'J': startjob(t + 1); break;
    case 'I': {
        char *p = strchr(t, ' ');
        if (list && !wanted) freeitems();
        if (p && nitems < MAXITEMS && (items[nitems] = AllocVec(strlen(p), MEMF_ANY))) strcpy(items[nitems++], p + 1);
        break; }
    case 'E': wanted = 0; if (!busy) strcpy(status, "Ready"); dBar = TRUE; if (nitems) openlist(t[1]); break;
    }
}

static void hangup(const char *why)
{
    if (s >= 0) CloseSocket(s);
    s = -1; lfill = 0; busy = asking = FALSE; right[0] = 0; closelist(); freeitems();
    if (online) { addline('e', why, strlen(why), FALSE); online = FALSE; }
    strcpy(status, "Connecting..."); dBar = TRUE;
}

static void dial(void)
{
    struct sockaddr_in a;
    if ((s = socket(AF_INET, SOCK_STREAM, 0)) < 0) return;
    memset(&a, 0, sizeof(a));
    a.sin_len = sizeof(a); a.sin_family = AF_INET; a.sin_port = port; a.sin_addr.s_addr = inet_addr((STRPTR)host);
    if (connect(s, (struct sockaddr *)&a, sizeof(a)) < 0) { CloseSocket(s); s = -1; }
    else { char t[12]; sprintf(t, "%d", (int)cols); sendline('C', t, strlen(t)); }
}

static void receive(void)
{
    LONG n = recv(s, net, sizeof(net), 0), i;
    if (n <= 0) { hangup("The connection ended. The chat is safe: start Opencode again to go on."); return; }
    if (!online) { online = TRUE; WindowToFront(win); ActivateWindow(win); }
    for (i = 0; i < n; i++) {
        if (net[i] == '\n') { lbuf[lfill] = 0; if (lfill) got_line(lbuf, lfill); lfill = 0; }
        else if (lfill < sizeof(lbuf) - 1) lbuf[lfill++] = net[i];
    }
}

/* ---- keys, mouse and menus ---- */
static void answer(LONG i) { sendline("YAN"[i], "", 0); asking = FALSE; strcpy(status, i == 2 ? "You said no" : "You said yes"); dBar = TRUE; }

static void stopit(void) { if (busy) { sendline('X', "", 0); asking = FALSE; strcpy(status, "Stopping..."); dBar = TRUE; } }

static void setin(const char *t) { strcpy(in, t); inLen = cur = strlen(in); dIn = TRUE; }

static void enter(void)
{
    if (!inLen) return;
    if (s < 0) { strcpy(status, "Not connected yet: look at the other window"); dBar = TRUE; return; }
    if (busy) { strcpy(status, "The model is still working. Esc stops it."); dBar = TRUE; return; }
    if (inLen < 256) { if (nhist == HIST) { memmove(hist[0], hist[1], (HIST - 1) * 256); nhist--; } in[inLen] = 0; strcpy(hist[nhist++], in); }
    hpos = nhist; sendline('M', in, inLen); busy = TRUE; began = now(); follow = TRUE; setin(""); dText = TRUE;
}

static void insert(const char *t, LONG n)
{
    if (inLen + n > INMAX) return;
    memmove(in + cur + n, in + cur, inLen - cur); memcpy(in + cur, t, n); inLen += n; cur += n; in[inLen] = 0; dIn = TRUE;
}

/* ---- copy and paste: the Amiga's own clipboard, so it works with other programs ---- */
static void note(const char *t) { sprintf(status, "%.100s", t); dBar = TRUE; }

static BOOL toclip(const char *t, LONG n)
{
    struct IFFHandle *f; BOOL ok = FALSE;
    if (!IFFParseBase || !(f = AllocIFF())) return FALSE;
    if ((f->iff_Stream = (ULONG)OpenClipboard(PRIMARY_CLIP))) {
        InitIFFasClip(f);
        if (!OpenIFF(f, IFFF_WRITE)) {
            ok = !PushChunk(f, MAKE_ID('F','T','X','T'), ID_FORM, IFFSIZE_UNKNOWN) && !PushChunk(f, 0, MAKE_ID('C','H','R','S'), IFFSIZE_UNKNOWN)
                && WriteChunkBytes(f, (APTR)t, n) == n && !PopChunk(f) && !PopChunk(f);
            CloseIFF(f);
        }
        CloseClipboard((struct ClipboardHandle *)f->iff_Stream);
    }
    FreeIFF(f); return ok;
}

static void copylines(struct Pos a, struct Pos z, const char *only)      /* only: these styles, or NULL for all */
{
    LONG l, i, n = 0, size = 1, count = 0; char *t, m[60];
    for (l = a.line; l <= z.line && l < nlines; l++) size += lines[l]->len + 1;
    if (!(t = AllocVec(size, MEMF_ANY))) { note("There is not enough memory to copy that"); return; }
    for (l = a.line; l <= z.line && l < nlines; l++) {
        struct Line *p = lines[l]; LONG end = l == z.line && z.at < p->len ? z.at : p->len;
        if (only && !strchr(only, p->style)) continue;
        if (count++) t[n++] = '\n';
        for (i = l == a.line ? a.at : 0; i < end; i++) if (p->text[i] != BOLD && p->text[i] != CODE) t[n++] = p->text[i];
    }
    if (only) while (n && t[n - 1] == '\n') { n--; count--; }
    if (count > 1) t[n++] = '\n';
    if (!n) note("There is nothing to copy there");
    else if (!toclip(t, n)) note("The clipboard could not be used");
    else { if (count > 1) sprintf(m, "Copied %d lines", (int)count); else sprintf(m, "Copied %d letters", (int)n); note(m); }
    FreeVec(t);
}

static void copy(void)                          /* the selection, or else what is being typed */
{
    if (sel) { if (before(&sa, &sb)) copylines(sa, sb, NULL); else copylines(sb, sa, NULL); if (held) nosel(); return; }      /* and on with the text */
    if (inLen) {
        LONG i; char *t = AllocVec(inLen, MEMF_ANY);
        if (!t) return;
        for (i = 0; i < inLen; i++) t[i] = in[i] == NL ? '\n' : in[i];
        note(toclip(t, inLen) ? "Copied what you typed" : "The clipboard could not be used"); FreeVec(t); return;
    }
    note("First drag over some text with the mouse");
}

static void copylast(BOOL code)                 /* the last answer, or the last block of code */
{
    struct Pos a = { 0, 0 }, z = { nlines - 1, 32767 };
    if (code) {
        while (z.line >= 0 && lines[z.line]->style != 'c') z.line--;
        for (a.line = z.line; a.line > 0 && lines[a.line - 1]->style == 'c';) a.line--;
    } else {
        for (a.line = nlines - 1; a.line >= 0 && lines[a.line]->style != 'u';) a.line--;
        a.line++; while (a.line < nlines && (!lines[a.line]->len || !strchr("nhc", lines[a.line]->style))) a.line++;
    }
    if (z.line < 0 || a.line > z.line) { note(code ? "There is no code on this page" : "There is no answer yet"); return; }
    copylines(a, z, code ? "c" : "nhc");
}

static void paste(void)
{
    struct IFFHandle *f; struct ContextNode *cn; static char b[512]; LONG n, i, k, was = inLen; BOOL full = FALSE;
    if (list) closelist();
    if (!IFFParseBase || !(f = AllocIFF())) { note("The clipboard could not be used"); return; }
    if ((f->iff_Stream = (ULONG)OpenClipboard(PRIMARY_CLIP))) {
        InitIFFasClip(f);
        if (!OpenIFF(f, IFFF_READ)) {
            if (!StopChunk(f, MAKE_ID('F','T','X','T'), MAKE_ID('C','H','R','S')))
                while (!full && !ParseIFF(f, IFFPARSE_SCAN))
                    if ((cn = CurrentChunk(f)) && cn->cn_ID == MAKE_ID('C','H','R','S'))
                        while (!full && (n = ReadChunkBytes(f, b, sizeof(b))) > 0) {
                            static char o[2048];
                            for (i = k = 0; i < n; i++) {
                                UBYTE h = b[i];
                                if (h == '\n') o[k++] = NL; else if (h == 9) { memcpy(o + k, "    ", 4); k += 4; } else if ((h >= 32 && h < 127) || h >= 160) o[k++] = h;
                            }
                            if (inLen + k > INMAX) { k = INMAX - inLen; full = TRUE; }
                            insert(o, k);
                        }
            CloseIFF(f);
        }
        CloseClipboard((struct ClipboardHandle *)f->iff_Stream);
    }
    FreeIFF(f);
    if (inLen > was && cur == inLen) while (cur > was && in[cur - 1] == NL) { inLen--; cur--; in[inLen] = 0; }      /* no empty lines at the end */
    if (full) note("That was too long: only the first part was pasted"); else if (inLen == was) note("There is no text in the clipboard");
}

/* ---- the mouse in the text ---- */
static struct Pos where(LONG x, LONG y)         /* the letter under the mouse */
{
    struct Pos p = { 0, 0 }; LONG r = top + (y - y0) / ch, col = (x - x0 + cw / 2) / cw, i; struct Row *q; struct Line *l;
    if (y < y0) r = top;
    if (r >= top + vis) r = top + vis - 1;
    if (r >= nrows) { r = nrows - 1; col = 9999; }
    if (r < 0) return p;
    q = &rows[r]; l = lines[q->line]; p.line = q->line; col -= q->indent;
    for (i = 0; i < q->len; i++) { if (l->text[q->start + i] == BOLD || l->text[q->start + i] == CODE) continue; if (col-- <= 0) break; }
    p.at = q->start + i; return p;
}

static void dragto(void)
{
    struct Pos p = where(mx, my);
    if (p.line == sb.line && p.at == sb.at) return;
    sb = p; sel = sa.line != sb.line || sa.at != sb.at; dText = TRUE;
}

static void dragend(void) { if (!drag) return; drag = FALSE; ModifyIDCMP(win, IDCMP_ALWAYS); if (!sel) nosel(); else note("Right Amiga and C copies this"); }

static void press(LONG x, LONG y, BOOL sh, ULONG sec, ULONG mic)
{
    static ULONG s0, m0; static struct Pos last; struct Pos p; struct Line *l;
    if (!nrows) return;
    mx = x; my = y; p = where(x, y);
    if (sh && sel) { sb = p; dText = TRUE; }
    else {
        BOOL twice = p.line == last.line && p.at - last.at < 2 && last.at - p.at < 2 && DoubleClick(s0, m0, sec, mic);
        nosel(); sa = sb = p; last = p; s0 = sec; m0 = mic; l = lines[p.line];
        if (twice) {                            /* a double click takes the word */
            #define PART(h) ((UBYTE)(h) > 32 && !strchr("\"'()[]{},;", h))
            LONG at = p.at; if (at && (at >= l->len || !PART(l->text[at]))) at--;
            for (sa.at = at; sa.at > 0 && PART(l->text[sa.at - 1]);) sa.at--;
            for (sb.at = at; sb.at < l->len && PART(l->text[sb.at]);) sb.at++;
            sel = sb.at > sa.at; dText = TRUE; if (sel) { held = follow; follow = FALSE; } if (sel) note("Right Amiga and C copies this");
            return;
        }
    }
    drag = TRUE; held = held || follow; follow = FALSE; ModifyIDCMP(win, IDCMP_ALWAYS | IDCMP_MOUSEMOVE | IDCMP_INTUITICKS);
}

static void rub(LONG at) { if (at < 0 || at >= inLen) return; memmove(in + at, in + at + 1, inLen - at); inLen--; cur = at; dIn = TRUE; }

static void bigger(LONG way);

static BOOL listkey(UWORD c, char *b, LONG n)    /* TRUE: used */
{
    switch (c) {
    case 0x45: closelist(); return TRUE;
    case 0x43: case 0x44: pick(); return TRUE;
    case 0x4C: lmove(-1); return TRUE;
    case 0x4D: lmove(1); return TRUE;
    case 0x48: lmove(1 - vis); return TRUE;
    case 0x49: lmove(vis - 1); return TRUE;
    case 0x70: lmove(-nshown); return TRUE;
    case 0x71: lmove(nshown); return TRUE;
    case 0x7A: scroll(ltop - 3); return TRUE;
    case 0x7B: scroll(ltop + 3); return TRUE;
    case 0x41: if (findLen) { find[--findLen] = 0; filter(); } return TRUE;
    }
    if (n == 1 && (UBYTE)b[0] >= 32 && findLen < (LONG)sizeof(find) - 1) { find[findLen++] = b[0]; find[findLen] = 0; filter(); }
    return TRUE;
}

static void key(struct IntuiMessage *m)
{
    UWORD c = m->Code, q = m->Qualifier; BOOL sh = q & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT);
    struct InputEvent ie; char b[16]; LONG n, i;
    if (c & 0x80) return;
    memset(&ie, 0, sizeof(ie)); ie.ie_Class = IECLASS_RAWKEY; ie.ie_Code = c; ie.ie_Qualifier = q;
    ie.ie_EventAddress = m->IAddress ? *(APTR *)m->IAddress : NULL;     /* for accents */
    if (list && !(q & (IEQUALIFIER_RCOMMAND | IEQUALIFIER_LCOMMAND))) {
        n = MapRawKey(&ie, (STRPTR)b, sizeof(b), NULL);
        if (sh && c == 0x4C) c = 0x48;
        if (sh && c == 0x4D) c = 0x49;
        listkey(c, b, n); return;
    }
    if (asking && !inLen && (c == 0x15 || c == 0x20 || c == 0x36)) { if (c != 0x20 || !twoway) answer(c == 0x15 ? 0 : c == 0x20 ? 1 : 2); return; }
    switch (c) {
    case 0x41: if (sh) { memmove(in, in + cur, inLen - cur + 1); inLen -= cur; cur = 0; dIn = TRUE; } else rub(cur - 1); return;
    case 0x46: rub(cur); return;
    case 0x43: case 0x44: if (sh) insert("\001", 1); else enter(); return;      /* with Shift: a new line */
    case 0x45: if (sel && !busy) nosel(); else stopit(); return;
    case 0x4F: cur = sh ? 0 : cur ? cur - 1 : 0; dIn = TRUE; return;
    case 0x4E: cur = sh ? inLen : cur < inLen ? cur + 1 : cur; dIn = TRUE; return;
    case 0x4C: if (sh) scroll(top - vis + 1); else if (hpos > 0) setin(hist[--hpos]); return;
    case 0x4D: if (sh) scroll(top + vis - 1); else if (hpos < nhist) { hpos++; setin(hpos < nhist ? hist[hpos] : ""); } return;
    case 0x48: scroll(top - vis + 1); return;           /* Page Up and Down, Home, End */
    case 0x49: scroll(top + vis - 1); return;
    case 0x70: scroll(0); return;
    case 0x71: scroll(nrows); return;
    case 0x7A: scroll(top - 3); return;                 /* mouse wheel */
    case 0x7B: scroll(top + 3); return;
    }
    n = MapRawKey(&ie, (STRPTR)b, sizeof(b), NULL);
    if (q & (IEQUALIFIER_RCOMMAND | IEQUALIFIER_LCOMMAND)) { if (n == 1 && (b[0] == '=' || b[0] == '+')) bigger(1); return; }
    for (i = 0; i < n; i++) if (((UBYTE)b[i] >= 32 && (UBYTE)b[i] < 127) || (UBYTE)b[i] >= 160) insert(b + i, 1);
}

static const struct { const char *label, *font; UBYTE size; } sizes[] = {
    { "Tiny", "topaz.font", 8 }, { "Small", "courier.font", 11 }, { "Medium", "courier.font", 13 },
    { "Large", "courier.font", 15 }, { "Very large", "courier.font", 18 }, { "Huge", "courier.font", 24 } };
enum { M_NEW = 1, M_OPEN, M_STOP, M_ABOUT, M_QUIT, M_FONT, M_BIGGER, M_SMALLER, M_MODEL, M_PROJ, M_NEWPROJ, M_RUN, M_UNDO, M_REDO, M_DIFF, M_DIFFALL, M_PUBLISH, M_CUT, M_COPY, M_PASTE, M_ANSWER, M_CODE, M_SIZE };
static struct NewMenu nm[] = {
    { NM_TITLE, "opencode", 0, 0, 0, 0 },
    { NM_ITEM, "New chat", "N", 0, 0, (APTR)M_NEW },
    { NM_ITEM, "Old chats...", "O", 0, 0, (APTR)M_OPEN },
    { NM_ITEM, "Models...", "M", 0, 0, (APTR)M_MODEL },
    { NM_ITEM, "Stop", "S", 0, 0, (APTR)M_STOP },
    { NM_ITEM, NM_BARLABEL, 0, 0, 0, 0 },
    { NM_ITEM, "About...", 0, 0, 0, (APTR)M_ABOUT },
    { NM_ITEM, "Quit", "Q", 0, 0, (APTR)M_QUIT },
    { NM_TITLE, "Edit", 0, 0, 0, 0 },
    { NM_ITEM, "Cut what you typed", "X", 0, 0, (APTR)M_CUT },
    { NM_ITEM, "Copy", "C", 0, 0, (APTR)M_COPY },
    { NM_ITEM, "Paste", "V", 0, 0, (APTR)M_PASTE },
    { NM_ITEM, NM_BARLABEL, 0, 0, 0, 0 },
    { NM_ITEM, "Copy the last answer", "A", 0, 0, (APTR)M_ANSWER },
    { NM_ITEM, "Copy the last code", "K", 0, 0, (APTR)M_CODE },
    { NM_TITLE, "Change", 0, 0, 0, 0 },
    { NM_ITEM, "Undo", "Z", 0, 0, (APTR)M_UNDO },
    { NM_ITEM, "Redo", "Y", 0, 0, (APTR)M_REDO },
    { NM_ITEM, NM_BARLABEL, 0, 0, 0, 0 },
    { NM_ITEM, "Show the last change", "D", 0, 0, (APTR)M_DIFF },
    { NM_ITEM, "Show all changes", 0, 0, 0, (APTR)M_DIFFALL },
    { NM_TITLE, "Project", 0, 0, 0, 0 },
    { NM_ITEM, "Run a program...", "R", 0, 0, (APTR)M_RUN },
    { NM_ITEM, "Publish on GitHub...", 0, 0, 0, (APTR)M_PUBLISH },
    { NM_ITEM, NM_BARLABEL, 0, 0, 0, 0 },
    { NM_ITEM, "Projects...", "P", 0, 0, (APTR)M_PROJ },
    { NM_ITEM, "New project...", 0, 0, 0, (APTR)M_NEWPROJ },
    { NM_TITLE, "Text", 0, 0, 0, 0 },
    { NM_ITEM, "Bigger", "+", 0, 0, (APTR)M_BIGGER },
    { NM_ITEM, "Smaller", "-", 0, 0, (APTR)M_SMALLER },
    { NM_ITEM, NM_BARLABEL, 0, 0, 0, 0 },
    { NM_ITEM, "Tiny", 0, 0, 0, (APTR)(M_SIZE + 0) },
    { NM_ITEM, "Small", 0, 0, 0, (APTR)(M_SIZE + 1) },
    { NM_ITEM, "Medium", 0, 0, 0, (APTR)(M_SIZE + 2) },
    { NM_ITEM, "Large", 0, 0, 0, (APTR)(M_SIZE + 3) },
    { NM_ITEM, "Very large", 0, 0, 0, (APTR)(M_SIZE + 4) },
    { NM_ITEM, "Huge", 0, 0, 0, (APTR)(M_SIZE + 5) },
    { NM_ITEM, NM_BARLABEL, 0, 0, 0, 0 },
    { NM_ITEM, "Other font...", "F", 0, 0, (APTR)M_FONT },
    { NM_END, 0, 0, 0, 0, 0 } };

static void setsize(LONG i) { if (i >= 0 && i < 6 && newfont(sizes[i].font, sizes[i].size)) { layout(TRUE); saveprefs(); } }

static void bigger(LONG way)
{
    LONG i;
    if (way > 0) { for (i = 0; i < 6; i++) if (sizes[i].size > ta.ta_YSize) { setsize(i); return; } }
    else for (i = 5; i >= 0; i--) if (sizes[i].size < ta.ta_YSize) { setsize(i); return; }
}

static void about(void)
{
    static struct EasyStruct e = { sizeof(e), 0, (STRPTR)"About Opencode", (STRPTR)"Opencode for the Amiga, version 1.0\n\n"
        "opencode works in a container; this window shows it.\n\nReturn sends, Esc stops the model\nUp and Down: what you typed before\n"
        "Shift with Up and Down: a page back or on\nY, A or N answers a question: yes, always, no\nDrag over text and press right Amiga C to copy, V to paste\nShift and Return starts a new line\n/help shows the commands", (STRPTR)"OK" };
    EasyRequestArgs(win, &e, NULL, NULL);
}

static void slash(const char *t)                 /* a command from the menu; what is being typed stays */
{
    if (s < 0 || busy) { strcpy(status, busy ? "The model is still working. Esc stops it." : "Not connected"); dBar = TRUE; return; }
    closelist(); sendline('M', t, strlen(t)); busy = TRUE; began = now(); follow = TRUE; dText = TRUE;
}

static void leave(void)
{
    if (!running) { quit = TRUE; return; }
    strcpy(status, "First close the program that Opencode started"); dBar = TRUE; DisplayBeep(scr);
}

static void domenu(UWORD code)
{
    while (code != MENUNULL && !quit) {
        struct MenuItem *it = ItemAddress(menu, code); LONG id = (LONG)GTMENUITEM_USERDATA(it);
        switch (id) {
        case M_NEW: if (busy) { strcpy(status, "The model is still working. Esc stops it."); dBar = TRUE; } else { closelist(); sendline('W', "", 0); follow = TRUE; } break;
        case M_OPEN: wantlist('o'); break;
        case M_MODEL: wantlist('m'); break;
        case M_PROJ: wantlist('p'); break;
        case M_RUN: wantlist('r'); break;
        case M_UNDO: slash("/undo"); break;
        case M_REDO: slash("/redo"); break;
        case M_DIFF: slash("/diff"); break;
        case M_DIFFALL: slash("/diff all"); break;
        case M_PUBLISH: slash("/publish"); break;
        case M_CUT: if (inLen) { nosel(); copy(); setin(""); } break;
        case M_COPY: copy(); break;
        case M_PASTE: paste(); break;
        case M_ANSWER: copylast(FALSE); break;
        case M_CODE: copylast(TRUE); break;
        case M_NEWPROJ: closelist(); setin("/new "); break;
        case M_STOP: stopit(); break;
        case M_ABOUT: about(); break;
        case M_QUIT: leave(); break;
        case M_FONT: askfont(); break;
        case M_BIGGER: bigger(1); break;
        case M_SMALLER: bigger(-1); break;
        default: if (id >= M_SIZE) setsize(id - M_SIZE);
        }
        code = it->NextSelect;
    }
}

static void events(void)
{
    struct IntuiMessage *m;
    while ((m = GT_GetIMsg(win->UserPort))) {
        ULONG cl = m->Class, sec = m->Seconds, mic = m->Micros; UWORD code = m->Code, qual = m->Qualifier; LONG x = m->MouseX, y = m->MouseY, i; ULONG t;
        if (cl == IDCMP_RAWKEY) key(m);
        GT_ReplyIMsg(m);
        switch (cl) {
        case IDCMP_CLOSEWINDOW: leave(); break;
        case IDCMP_NEWSIZE: layout(FALSE); break;
        case IDCMP_MENUPICK: domenu(code); break;
        case IDCMP_IDCMPUPDATE: GetAttr(PGA_Top, prop, &t); if ((LONG)t != (list ? ltop : top)) scroll(t); break;
        case IDCMP_MOUSEMOVE: if (drag) { mx = x; my = y; dragto(); } break;
        case IDCMP_INTUITICKS:                  /* held above or below the text: the page moves */
            if (drag && (my < y0 || my >= y0 + vis * ch)) { LONG was = top; scroll(top + (my < y0 ? -2 : 2)); follow = FALSE; if (top != was) { if (my < y0) held = FALSE; dragto(); } }
            break;
        case IDCMP_MOUSEBUTTONS:
            if (code == SELECTUP && drag) { mx = x; my = y; dragto(); dragend(); }
            if (code != SELECTDOWN) break;
            if (!list && x >= x0 - MARGIN && x <= x1 && y >= y0 && y < y0 + vis * ch) { press(x, y, qual & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT), sec, mic); break; }
            if (list) {                         /* a second click on the same line chooses it */
                i = ltop + (y - y0) / ch;
                if (y < y0 || y >= y0 + vis * ch || i >= nshown || x < x0 || x > x1) break;
                if (i == lsel && DoubleClick(lsec, lmic, sec, mic)) pick(); else { lsel = i; dText = TRUE; lsec = sec; lmic = mic; }
                break;
            }
            if (asking && y >= barY && y < barY + barH) for (i = 0; i < 3; i++) if (x >= btnX[i][0] && x <= btnX[i][1]) { answer(i); break; }
            if (y >= inY) {
                LONG first = (cur + 2) / cols - inRows + 1; if (first < 0) first = 0;
                i = (first + (y - inY) / ch) * cols + (x - x0) / cw - 2;
                cur = i < 0 ? 0 : i > inLen ? inLen : i; dIn = TRUE;
            }
            break;
        }
    }
}

static void say(const char *t) { struct EasyStruct e = { sizeof(e), 0, (STRPTR)"Opencode", (STRPTR)t, (STRPTR)"OK" }; EasyRequestArgs(NULL, &e, NULL, NULL); }

int main(int argc, char **argv)
{
    LONG i;
    ULONG size = 0;
    struct MsgPort *tp = NULL;
    struct timerequest *tr = NULL;
    BOOL timer = FALSE, ticking = FALSE;
    if (argc > 1) host = argv[1];
    if (argc > 2) port = atoi(argv[2]);
    me = FindTask(NULL); if ((jobSig = AllocSignal(-1)) < 0) return 20;
    if (!(SocketBase = OpenLibrary("bsdsocket.library", 0))) { say("The Amiga is not online.\nOpen the Opencode icon, or Go online first."); return 20; }
    GadToolsBase = OpenLibrary("gadtools.library", 39); DiskfontBase = OpenLibrary("diskfont.library", 36);
    AslBase = OpenLibrary("asl.library", 38); KeymapBase = OpenLibrary("keymap.library", 36);
    IFFParseBase = OpenLibrary("iffparse.library", 36);
    if (!GadToolsBase || !DiskfontBase || !KeymapBase) { say("Opencode needs Workbench 3.0 or newer."); goto end; }
    if (!(tp = CreateMsgPort()) || !(tr = (struct timerequest *)CreateIORequest(tp, sizeof(*tr))) || OpenDevice("timer.device", UNIT_VBLANK, (struct IORequest *)tr, 0)) goto end;
    timer = TRUE;
    if (!(scr = LockPubScreen(NULL)) || !(vi = GetVisualInfo(scr, TAG_DONE))) goto end;
    loadprefs();
    if (!newfont(fontname, ta.ta_YSize) && !newfont("topaz.font", 8)) goto end;
    if (wx < 0 || ww < 200 || wh < 100) { ww = scr->Width * 3 / 4; wh = (scr->Height - 20) * 9 / 10; wx = (scr->Width - ww) / 2; wy = scr->BarHeight + 2; }
    for (i = 0; i < NPENS; i++) {
        ULONG c = rgb[i];
        pen[i] = ObtainBestPen(scr->ViewPort.ColorMap, (c >> 16 & 255) * 0x01010101UL, (c >> 8 & 255) * 0x01010101UL, (c & 255) * 0x01010101UL, OBP_Precision, PRECISION_GUI, TAG_DONE);
        mine[i] = pen[i]; got[i] = pen[i] >= 0; if (!got[i]) pen[i] = DARK(i) ? 1 : 2;
    }
    for (i = 0; i < NPENS; i++) if (pen[i] == pen[P_BG] && !DARK(i)) pen[i] = pen[P_TEXT];      /* few colours: never black on black */
    size = scr->WBorTop + scr->Font->ta_YSize + 1;
    prop = NewObject(NULL, "propgclass", GA_ID, 1, GA_RelRight, -13, GA_Top, size + 1, GA_Width, 10, GA_RelHeight, -(LONG)size - 12, GA_RightBorder, TRUE,
        GA_RelVerify, TRUE, GA_Immediate, TRUE, GA_FollowMouse, TRUE, PGA_Freedom, FREEVERT, PGA_NewLook, TRUE, PGA_Borderless, TRUE,
        PGA_Total, 1, PGA_Visible, 1, PGA_Top, 0, ICA_TARGET, ICTARGET_IDCMP, TAG_DONE);
    menu = CreateMenus(nm, TAG_DONE);
    if (!prop || !menu || !LayoutMenus(menu, vi, GTMN_NewLookMenus, TRUE, TAG_DONE)) goto end;
    win = OpenWindowTags(NULL, WA_Title, title, WA_ScreenTitle, "Opencode for the Amiga", WA_Left, wx, WA_Top, wy, WA_Width, ww, WA_Height, wh,
        WA_MinWidth, 240, WA_MinHeight, 120, WA_MaxWidth, ~0, WA_MaxHeight, ~0, WA_PubScreen, scr, WA_AutoAdjust, TRUE, WA_Gadgets, prop,
        WA_CloseGadget, TRUE, WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_SizeGadget, TRUE, WA_SizeBRight, TRUE, WA_SmartRefresh, TRUE, WA_NoCareRefresh, TRUE,
        WA_Activate, FALSE, WA_NewLookMenus, TRUE, WA_ReportMouse, TRUE, WA_IDCMP, IDCMP_ALWAYS, TAG_DONE);
    if (!win) goto end;
    SetMenuStrip(win, menu); WindowToBack(win);         /* the password goes into the login window first */
    addline('h', "opencode", 8, FALSE); addline('i', "Connecting. If the other window asks for a password, type it there.", 67, FALSE);
    layout(TRUE); hangup("");
    while (!quit) {
        fd_set r; struct timeval t; ULONG sig; LONG n;
        redraw();
        sig = 1UL << win->UserPort->mp_SigBit | SIGBREAKF_CTRL_C | 1UL << jobSig;
        if (s < 0) {                            /* try again every second */
            if (!ticking) { tr->tr_node.io_Command = TR_ADDREQUEST; tr->tr_time.tv_secs = 1; tr->tr_time.tv_micro = 0; SendIO((struct IORequest *)tr); ticking = TRUE; }
            sig = Wait(sig | 1UL << tp->mp_SigBit);
            if (CheckIO((struct IORequest *)tr)) { WaitIO((struct IORequest *)tr); ticking = FALSE; dial(); }
        } else {
            FD_ZERO(&r); FD_SET(s, &r);
            t.tv_secs = 30; t.tv_micro = 0;
            n = WaitSelect(s + 1, &r, NULL, NULL, &t, &sig);
            if (n > 0 && FD_ISSET(s, &r)) receive();
        }
        if (sig & 1UL << jobSig) jobdone();
        events();
        if (sig & SIGBREAKF_CTRL_C) leave();
    }
    sendline('Z', "", 0);
    saveprefs();
end:
    freeitems(); FreeSignal(jobSig);
    if (timer) { if (ticking) { AbortIO((struct IORequest *)tr); WaitIO((struct IORequest *)tr); } CloseDevice((struct IORequest *)tr); }
    if (tr) DeleteIORequest((struct IORequest *)tr);
    if (tp) DeleteMsgPort(tp);
    if (s >= 0) CloseSocket(s);
    if (win) { ClearMenuStrip(win); CloseWindow(win); }
    if (prop) DisposeObject(prop);
    if (menu) FreeMenus(menu);
    if (scr) for (i = 0; i < NPENS; i++) if (got[i]) ReleasePen(scr->ViewPort.ColorMap, mine[i]);
    if (vi) FreeVisualInfo(vi);
    if (scr) UnlockPubScreen(NULL, scr);
    if (font) CloseFont(font);
    clearpage();
    if (IFFParseBase) CloseLibrary(IFFParseBase);
    if (KeymapBase) CloseLibrary(KeymapBase);
    if (AslBase) CloseLibrary(AslBase);
    if (DiskfontBase) CloseLibrary(DiskfontBase);
    if (GadToolsBase) CloseLibrary(GadToolsBase);
    CloseLibrary(SocketBase);
    return 0;
}
