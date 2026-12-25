/* Claude: a window for talking to Claude on phobos.     ClaudeApp [host] [port]
   The other end is claude-link, reached through an SSH tunnel; the lines between them are explained there.
   Text is kept as whole lines and wrapped here, so it fits any window and any font size. */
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
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/gadtools.h>
#include <proto/diskfont.h>
#include <proto/keymap.h>
#include <proto/asl.h>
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
#define INMAX    2000
#define INROWS   6
#define HIST     20
#define MARGIN   4
#define DARK(i)  ((i) == P_BG || (i) == P_YOUBG || (i) == P_CODEBG || (i) == P_BAR || (i) == P_BTNTEXT)
#define PREFS    "ENVARC:Claude.prefs"
#define BOLD 2
#define CODE 3

struct Library *SocketBase, *GadToolsBase, *DiskfontBase, *AslBase, *KeymapBase;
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
static char status[120] = "Not connected yet", question[80], title[100] = "Claude";
static BOOL busy, asking, quit, online;
static LONG btnX[3][2];
static const char *btn[3] = { "Yes", "Always", "No" };

static LONG s = -1;
static const char *host = "127.0.0.1";
static LONG port = 7474;
static UBYTE net[4096];
static char lbuf[4096];
static LONG lfill;

/* ---- the list of conversations ---- */
struct Conv { struct Node n; char id[40]; char name[100]; };
static struct List convs;
static struct Window *lwin;
static struct Gadget *lglist, *lview;
static LONG lsel = -1;
static ULONG lsec, lmic;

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
        for (i = 0; i < k; i++) FreeVec(lines[i]);
        memmove(lines, lines + k, (nlines - k) * sizeof(lines[0])); nlines -= k;
        i = nrows; wrapall(); top -= i - nrows; if (top < 0) top = 0;
    }
    if (!(p = AllocVec(sizeof(*p) + len, MEMF_ANY))) return;
    p->len = len; p->style = style; memcpy(p->text, t, len); p->text[len] = 0;
    lines[nlines++] = p; wrap(nlines - 1); dText = TRUE;
}

static void clearpage(void) { prov = FALSE; while (nlines) { nlines--; FreeVec(lines[nlines]); } nrows = 0; top = 0; follow = TRUE; dText = TRUE; }

/* ---- drawing ---- */
static void box(LONG x, LONG y, LONG xx, LONG yy, LONG p) { if (xx >= x && yy >= y) { SetAPen(win->RPort, pen[p]); SetDrMd(win->RPort, JAM1); RectFill(win->RPort, x, y, xx, yy); } }

static void setprop(void)
{
    SetGadgetAttrs(prop, win, NULL, PGA_Total, nrows ? nrows : 1, PGA_Visible, vis, PGA_Top, top, TAG_DONE);
}

static void drawrow(LONG n)
{
    struct RastPort *rp = win->RPort;
    static char out[260];
    LONG y = y0 + n * ch, r = top + n, used = 0, i, k, fg = P_TEXT, bg = P_BG;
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
        }
        for (i = 0; i < q->start; i++) { if (p->text[i] == BOLD) b = !b; if (p->text[i] == CODE) c = !c; }
        SetSoftStyle(rp, 0, FSF_BOLD);
        if (q->indent) { memset(out, ' ', q->indent); SetABPenDrMd(rp, pen[fg], pen[bg], JAM2); Text(rp, out, q->indent); used = q->indent; }
        for (i = 0; i < q->len; ) {
            for (k = 0; i < q->len && k < 250 && p->text[q->start + i] != BOLD && p->text[q->start + i] != CODE; i++) out[k++] = p->text[q->start + i];
            if (k) {
                SetSoftStyle(rp, b || allbold ? FSF_BOLD : 0, FSF_BOLD);
                SetABPenDrMd(rp, pen[c ? P_CODE : fg], pen[c ? P_CODEBG : bg], JAM2);
                Text(rp, out, k); used += k;
            }
            if (i < q->len) { if (p->text[q->start + i] == BOLD) b = !b; else if (p->text[q->start + i] == CODE) c = !c; else continue; i++; }
        }
        SetSoftStyle(rp, 0, FSF_BOLD);
    }
    box(x0 + used * cw, y, x1, y + ch - 1, bg);
    box(x0, y + ch - 1, x1, y + ch - 1, bg);           /* the gap between two lines */
}

static void drawtext(void)
{
    LONG i;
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
            LONG w = (strlen(btn[i]) + 2) * cw;
            box(x, barY + 1, x + w - 1, barY + barH - 2, P_BTN);
            put(x + cw, barY + 3, btn[i], strlen(btn[i]), P_BTNTEXT, P_BTN);
            btnX[i][0] = x; btnX[i][1] = x + w - 1; x += w + cw;
        }
    } else put(x, barY + 3, status, strlen(status), P_BARTEXT, P_BAR);
}

static LONG inneed(void) { LONG n = (inLen + 2) / cols + 1; return n > INROWS ? INROWS : n; }

static void drawin(void)                        /* "> " and then the text, cut at the window's edge */
{
    LONG first = (cur + 2) / cols - inRows + 1, i, k;
    static char row[260];
    if (first < 0) first = 0;
    for (i = 0; i < inRows; i++) {
        LONG a = (first + i) * cols - 2, n = 0;
        for (k = 0; k < cols && k < 256; k++, a++) row[n++] = a == -2 ? '>' : a < 0 || a >= inLen ? ' ' : in[a];
        put(x0, inY + i * ch, row, n, P_TEXT, P_BG);
        box(x0 + n * cw, inY + i * ch, x1, inY + (i + 1) * ch - 1, P_BG);
        box(x0, inY + (i + 1) * ch - 1, x1, inY + (i + 1) * ch - 1, P_BG);
    }
    k = cur + 2 - first * cols;
    put(x0 + k % cols * cw, inY + k / cols * ch, cur < inLen ? &in[cur] : " ", 1, P_BG, P_HEAD);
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
    if (t > nrows - vis) t = nrows - vis;
    if (t < 0) t = 0;
    follow = t >= nrows - vis;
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
    r = AllocAslRequestTags(ASL_FontRequest, ASLFO_Window, win, ASLFO_TitleText, "Font for Claude", ASLFO_InitialName, fontname,
        ASLFO_InitialSize, ta.ta_YSize, ASLFO_FixedWidthOnly, TRUE, ASLFO_MinHeight, 6, ASLFO_MaxHeight, 48, TAG_DONE);
    if (!r) return;
    if (AslRequest(r, NULL) && strlen(r->fo_Attr.ta_Name) < 60 && newfont(r->fo_Attr.ta_Name, r->fo_Attr.ta_YSize)) { layout(TRUE); saveprefs(); }
    FreeAslRequest(r);
}

/* ---- the window with conversations ---- */
static void freeconvs(void) { struct Node *n; while ((n = RemHead(&convs))) FreeVec(n); }

static void closelist(void)
{
    if (lwin) { CloseWindow(lwin); lwin = NULL; }
    if (lglist) { FreeGadgets(lglist); lglist = NULL; }
    freeconvs(); lsel = -1;
}

static void openlist(void)
{
    static struct TextAttr t8 = { (STRPTR)"topaz.font", 8, 0, 0 };
    struct NewGadget ng;
    struct Gadget *g;
    LONG bt = scr->WBorTop + scr->Font->ta_YSize + 1, w = 620, h = 220;
    if (w > scr->Width) w = scr->Width;
    if (h > scr->Height - 20) h = scr->Height - 20;
    memset(&ng, 0, sizeof(ng));
    if (!(g = CreateContext(&lglist))) return;
    ng.ng_VisualInfo = vi; ng.ng_TextAttr = &t8;
    ng.ng_LeftEdge = 10; ng.ng_TopEdge = bt + 6; ng.ng_Width = w - 20; ng.ng_Height = h - bt - 36; ng.ng_GadgetID = 1;
    lview = g = CreateGadget(LISTVIEW_KIND, g, &ng, GTLV_Labels, (ULONG)&convs, GTLV_ShowSelected, 0, TAG_DONE);
    ng.ng_TopEdge = h - 24; ng.ng_Width = 100; ng.ng_Height = 16; ng.ng_GadgetText = (STRPTR)"Open"; ng.ng_GadgetID = 2;
    g = CreateGadget(BUTTON_KIND, g, &ng, TAG_DONE);
    ng.ng_LeftEdge = w - 110; ng.ng_GadgetText = (STRPTR)"Cancel"; ng.ng_GadgetID = 3;
    g = CreateGadget(BUTTON_KIND, g, &ng, TAG_DONE);
    if (g) lwin = OpenWindowTags(NULL, WA_Title, "Open a conversation: double-click, or arrows and Return", WA_Left, (scr->Width - w) / 2, WA_Top, (scr->Height - h) / 2, WA_Width, w, WA_Height, h,
        WA_Gadgets, lglist, WA_PubScreen, scr, WA_Activate, TRUE, WA_CloseGadget, TRUE, WA_DragBar, TRUE, WA_DepthGadget, TRUE,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_REFRESHWINDOW | IDCMP_VANILLAKEY | IDCMP_RAWKEY | LISTVIEWIDCMP | BUTTONIDCMP, TAG_DONE);
    if (lwin) GT_RefreshWindow(lwin, NULL); else closelist();
}

static void pick(void)
{
    struct Node *n = convs.lh_Head; LONG i = lsel; char id[40];
    if (i < 0) return;
    while (i-- && n->ln_Succ) n = n->ln_Succ;
    if (!n->ln_Succ) return;
    strcpy(id, ((struct Conv *)n)->id); closelist();
    if (busy) { strcpy(status, "Claude is still working. Esc stops it."); dBar = TRUE; return; }
    sendline('O', id, strlen(id)); busy = TRUE; strcpy(status, "Opening..."); dBar = TRUE;
}

static void listevents(void)
{
    struct IntuiMessage *m;
    while (lwin && (m = GT_GetIMsg(lwin->UserPort))) {
        ULONG cl = m->Class, sec = m->Seconds, mic = m->Micros; UWORD code = m->Code;
        struct Gadget *g = (struct Gadget *)m->IAddress;
        GT_ReplyIMsg(m);
        if (cl == IDCMP_CLOSEWINDOW || (cl == IDCMP_VANILLAKEY && code == 27)) closelist();
        else if (cl == IDCMP_VANILLAKEY && code == 13) pick();
        else if (cl == IDCMP_RAWKEY && (code == 0x4C || code == 0x4D)) {
            struct Node *n; LONG c = 0;
            for (n = convs.lh_Head; n->ln_Succ; n = n->ln_Succ) c++;
            lsel += code == 0x4D ? 1 : -1; if (lsel >= c) lsel = c - 1; if (lsel < 0) lsel = 0;
            GT_SetGadgetAttrs(lview, lwin, NULL, GTLV_Selected, lsel, GTLV_MakeVisible, lsel, TAG_DONE);
        }
        else if (cl == IDCMP_REFRESHWINDOW) { GT_BeginRefresh(lwin); GT_EndRefresh(lwin, TRUE); }
        else if (cl == IDCMP_GADGETUP && g->GadgetID == 3) closelist();
        else if (cl == IDCMP_GADGETUP && g->GadgetID == 2) pick();
        else if (cl == IDCMP_GADGETUP && g->GadgetID == 1) {
            BOOL dbl = lsel == code && DoubleClick(lsec, lmic, sec, mic);
            lsel = code; lsec = sec; lmic = mic;
            if (dbl) pick();
        }
    }
}

/* ---- the network ---- */
static void settitle(const char *t) { sprintf(title, "Claude: %.80s", t); SetWindowTitles(win, title, (STRPTR)~0); }

static void got_line(char *t, LONG n)
{
    switch (t[0]) {
    case 'L': if (n >= 2) addline(t[1], t + 2, n - 2, FALSE); break;
    case 'P': if (n >= 2) addline(t[1], t + 2, n - 2, TRUE); break;
    case 'S': sprintf(status, "%.70s   (Esc stops)", t + 1); dBar = TRUE; break;
    case 'R': busy = asking = FALSE; strcpy(status, "Ready"); dBar = TRUE; break;
    case 'Q': sprintf(question, "%.70s", t + 1); asking = TRUE; dBar = TRUE; DisplayBeep(scr); break;
    case 'K': asking = FALSE; dBar = TRUE; break;
    case 'B': clearpage(); break;
    case 'T': settitle(t + 1); break;
    case 'I': {
        struct Conv *c = AllocVec(sizeof(*c), MEMF_CLEAR);
        if (c && n > 38 && !lwin) { memcpy(c->id, t + 1, 36); sprintf(c->name, "%.90s", t + 38); c->n.ln_Name = c->name; AddTail(&convs, &c->n); }
        else FreeVec(c);
        break; }
    case 'E': if (!lwin) openlist(); if (!busy) { strcpy(status, "Ready"); dBar = TRUE; } break;
    }
}

static void hangup(const char *why)
{
    if (s >= 0) CloseSocket(s);
    s = -1; lfill = 0; busy = asking = FALSE;
    if (online) { addline('e', why, strlen(why), FALSE); online = FALSE; }
    strcpy(status, "Waiting for the login to phobos..."); dBar = TRUE;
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
    if (n <= 0) { hangup("The connection to phobos ended."); return; }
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
    if (s < 0) { strcpy(status, "Not connected: log in to phobos in the other window first"); dBar = TRUE; return; }
    if (busy) { strcpy(status, "Claude is still working. Esc stops it."); dBar = TRUE; return; }
    if (inLen < 256) { if (nhist == HIST) { memmove(hist[0], hist[1], (HIST - 1) * 256); nhist--; } in[inLen] = 0; strcpy(hist[nhist++], in); }
    hpos = nhist; sendline('M', in, inLen); busy = TRUE; follow = TRUE; setin(""); dText = TRUE;
}

static void insert(const char *t, LONG n)
{
    if (inLen + n > INMAX) return;
    memmove(in + cur + n, in + cur, inLen - cur); memcpy(in + cur, t, n); inLen += n; cur += n; in[inLen] = 0; dIn = TRUE;
}

static void rub(LONG at) { if (at < 0 || at >= inLen) return; memmove(in + at, in + at + 1, inLen - at); inLen--; cur = at; dIn = TRUE; }

static void bigger(LONG way);

static void key(struct IntuiMessage *m)
{
    UWORD c = m->Code, q = m->Qualifier; BOOL sh = q & (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT);
    struct InputEvent ie; char b[16]; LONG n, i;
    if (c & 0x80) return;
    if (asking && !inLen && (c == 0x15 || c == 0x20 || c == 0x36)) { answer(c == 0x15 ? 0 : c == 0x20 ? 1 : 2); return; }
    switch (c) {
    case 0x41: if (sh) { memmove(in, in + cur, inLen - cur + 1); inLen -= cur; cur = 0; dIn = TRUE; } else rub(cur - 1); return;
    case 0x46: rub(cur); return;
    case 0x43: case 0x44: enter(); return;
    case 0x45: stopit(); return;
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
    memset(&ie, 0, sizeof(ie)); ie.ie_Class = IECLASS_RAWKEY; ie.ie_Code = c; ie.ie_Qualifier = q;
    ie.ie_EventAddress = m->IAddress ? *(APTR *)m->IAddress : NULL;     /* for accents */
    n = MapRawKey(&ie, (STRPTR)b, sizeof(b), NULL);
    if (q & (IEQUALIFIER_RCOMMAND | IEQUALIFIER_LCOMMAND)) { if (n == 1 && (b[0] == '=' || b[0] == '+')) bigger(1); return; }
    for (i = 0; i < n; i++) if (((UBYTE)b[i] >= 32 && (UBYTE)b[i] < 127) || (UBYTE)b[i] >= 160) insert(b + i, 1);
}

static const struct { const char *label, *font; UBYTE size; } sizes[] = {
    { "Tiny", "topaz.font", 8 }, { "Small", "courier.font", 11 }, { "Medium", "courier.font", 13 },
    { "Large", "courier.font", 15 }, { "Very large", "courier.font", 18 }, { "Huge", "courier.font", 24 } };
enum { M_NEW = 1, M_OPEN, M_STOP, M_ABOUT, M_QUIT, M_FONT, M_BIGGER, M_SMALLER, M_SIZE };
static struct NewMenu nm[] = {
    { NM_TITLE, "Claude", 0, 0, 0, 0 },
    { NM_ITEM, "New conversation", "N", 0, 0, (APTR)M_NEW },
    { NM_ITEM, "Open conversation...", "O", 0, 0, (APTR)M_OPEN },
    { NM_ITEM, "Stop Claude", "S", 0, 0, (APTR)M_STOP },
    { NM_ITEM, NM_BARLABEL, 0, 0, 0, 0 },
    { NM_ITEM, "About...", 0, 0, 0, (APTR)M_ABOUT },
    { NM_ITEM, "Quit", "Q", 0, 0, (APTR)M_QUIT },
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
    static struct EasyStruct e = { sizeof(e), 0, (STRPTR)"About Claude", (STRPTR)"Claude for the Amiga, version 1.0\n\n"
        "Claude runs on phobos; this window shows it.\n\nReturn sends, Esc stops Claude\nUp and Down: what you typed before\n"
        "Shift with Up and Down: a page back or on\nY, A or N answers a question: yes, always, no", (STRPTR)"OK" };
    EasyRequestArgs(win, &e, NULL, NULL);
}

static void domenu(UWORD code)
{
    while (code != MENUNULL && !quit) {
        struct MenuItem *it = ItemAddress(menu, code); LONG id = (LONG)GTMENUITEM_USERDATA(it);
        switch (id) {
        case M_NEW: if (busy) { strcpy(status, "Claude is still working. Esc stops it."); dBar = TRUE; } else { sendline('W', "", 0); } break;
        case M_OPEN: if (s < 0) break; if (!lwin) { freeconvs(); strcpy(status, "Reading the list..."); dBar = TRUE; sendline('G', "", 0); } break;
        case M_STOP: stopit(); break;
        case M_ABOUT: about(); break;
        case M_QUIT: quit = TRUE; break;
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
        ULONG cl = m->Class; UWORD code = m->Code; LONG x = m->MouseX, y = m->MouseY, i; ULONG t;
        if (cl == IDCMP_RAWKEY) key(m);
        GT_ReplyIMsg(m);
        switch (cl) {
        case IDCMP_CLOSEWINDOW: quit = TRUE; break;
        case IDCMP_NEWSIZE: layout(FALSE); break;
        case IDCMP_MENUPICK: domenu(code); break;
        case IDCMP_IDCMPUPDATE: GetAttr(PGA_Top, prop, &t); if ((LONG)t != top) scroll(t); break;
        case IDCMP_MOUSEBUTTONS:
            if (code != SELECTDOWN) break;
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

static void say(const char *t) { struct EasyStruct e = { sizeof(e), 0, (STRPTR)"Claude", (STRPTR)t, (STRPTR)"OK" }; EasyRequestArgs(NULL, &e, NULL, NULL); }

int main(int argc, char **argv)
{
    LONG i;
    ULONG size = 0;
    struct MsgPort *tp = NULL;
    struct timerequest *tr = NULL;
    BOOL timer = FALSE, ticking = FALSE;
    if (argc > 1) host = argv[1];
    if (argc > 2) port = atoi(argv[2]);
    NewList(&convs);
    if (!(SocketBase = OpenLibrary("bsdsocket.library", 0))) { say("The Amiga is not online.\nOpen the Claude icon, or Go online first."); return 20; }
    GadToolsBase = OpenLibrary("gadtools.library", 39); DiskfontBase = OpenLibrary("diskfont.library", 36);
    AslBase = OpenLibrary("asl.library", 38); KeymapBase = OpenLibrary("keymap.library", 36);
    if (!GadToolsBase || !DiskfontBase || !KeymapBase) { say("Claude needs Workbench 3.0 or newer."); goto end; }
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
    win = OpenWindowTags(NULL, WA_Title, title, WA_ScreenTitle, "Claude for the Amiga", WA_Left, wx, WA_Top, wy, WA_Width, ww, WA_Height, wh,
        WA_MinWidth, 240, WA_MinHeight, 120, WA_MaxWidth, ~0, WA_MaxHeight, ~0, WA_PubScreen, scr, WA_AutoAdjust, TRUE, WA_Gadgets, prop,
        WA_CloseGadget, TRUE, WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_SizeGadget, TRUE, WA_SizeBRight, TRUE, WA_SmartRefresh, TRUE, WA_NoCareRefresh, TRUE,
        WA_Activate, FALSE, WA_NewLookMenus, TRUE, WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_NEWSIZE | IDCMP_RAWKEY | IDCMP_MENUPICK | IDCMP_MOUSEBUTTONS | IDCMP_IDCMPUPDATE, TAG_DONE);
    if (!win) goto end;
    SetMenuStrip(win, menu); WindowToBack(win);         /* the password goes into the login window first */
    addline('h', "Claude", 6, FALSE); addline('i', "Waiting for the login to phobos. Type your password in the other window.", 72, FALSE);
    layout(TRUE); hangup("");
    while (!quit) {
        fd_set r; struct timeval t; ULONG sig; LONG n;
        redraw();
        sig = 1UL << win->UserPort->mp_SigBit | SIGBREAKF_CTRL_C; if (lwin) sig |= 1UL << lwin->UserPort->mp_SigBit;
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
        events(); listevents();
        if (sig & SIGBREAKF_CTRL_C) quit = TRUE;
    }
    sendline('Z', "", 0);
    saveprefs();
end:
    closelist();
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
    if (KeymapBase) CloseLibrary(KeymapBase);
    if (AslBase) CloseLibrary(AslBase);
    if (DiskfontBase) CloseLibrary(DiskfontBase);
    if (GadToolsBase) CloseLibrary(GadToolsBase);
    CloseLibrary(SocketBase);
    return 0;
}
