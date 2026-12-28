/* ShedTemp: one or two temperatures in very big digits, sent by Home Assistant through an MQTT broker.
   ShedTemp.settings, beside the program, one per line: broker address, topic, the words under the number, and if you
   like a second topic and its words. A number after a topic is the minutes until a reading counts as old (5 if left out).
   The message is "10.9 17:24" (degrees C, time measured) or "none" when the sensor is not reporting. */
#include <exec/types.h>
#include <intuition/intuition.h>
#include <graphics/gfxmacros.h>
#include <graphics/view.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <sys/types.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <netinet/in.h>
#include <netdb.h>
#include <proto/bsdsocket.h>
#include <string.h>
#include <stdlib.h>

#define PORT   1883
#define OLD    5            /* minutes without news before the number is taken away */
#define MOST   2
#define PING   30
#define SILENT 90           /* seconds without an answer to a ping before connecting again */
#define RETRY  10

struct Library *SocketBase;
static struct Window *win;
static struct Screen *scr;
static LONG black = -1, white = -1;
static char host[80];
static struct Reading {
    char topic[80], label[80], number[8], when[8], status[160], shown[200];
    LONG old, last;
    BOOL have;
} reading[MOST];
static int count;

static struct sockaddr_in addr;
static int sock = -1, connecting;
static UBYTE in[512];
static int inLen;
static LONG lastHeard, lastPing, lastTry = -1000;

static LONG now(void)
{
    struct DateStamp d;
    DateStamp(&d);
    return (d.ds_Days % 10000) * 86400 + d.ds_Minute * 60 + d.ds_Tick / 50;
}

static void readSettings(void)
{
    char line[80], *space;
    struct Reading *q;
    int i, n;
    BPTR f = Open("PROGDIR:ShedTemp.settings", MODE_OLDFILE);
    for (i = 0; i < MOST; i++) { strcpy(reading[i].label, "Temperature"); strcpy(reading[i].number, "--.-"); }
    count = 1;                                                  /* one empty number is shown even without settings */
    if (!f) return;
    for (i = 0; i < 1 + 2 * MOST && FGets(f, line, sizeof(line) - 1); i++) {
        for (n = strlen(line); n && (UBYTE)line[n - 1] <= ' '; ) line[--n] = 0;
        if (!n) continue;
        if (i == 0) { strcpy(host, line); continue; }
        q = &reading[(i - 1) / 2];
        if (i & 1) {
            q->old = OLD * 60;
            if ((space = strchr(line, ' '))) { *space = 0; if (atoi(space + 1) > 0) q->old = atoi(space + 1) * 60; }
            strcpy(q->topic, line);
            count = (i + 1) / 2;
        } else strcpy(q->label, line);
    }
    Close(f);
}

/* ---- drawing ---- */

/* which bars of a seven-bar digit are lit: 1 top, 2 top right, 4 bottom right, 8 bottom, 16 bottom left, 32 top left, 64 middle */
static int bars(char c)
{
    static const UBYTE digit[] = { 63, 6, 91, 79, 102, 109, 125, 7, 127, 111 };
    if (c >= '0' && c <= '9') return digit[c - '0'];
    return c == '-' ? 64 : c == 'C' ? 57 : 0;
}

static void box(int x, int y, int w, int h)
{
    if (w > 0 && h > 0) RectFill(win->RPort, x, y, x + w - 1, y + h - 1);
}

/* a bar with pointed ends; tx, ty are the thickness across and down (screen dots may not be square) */
static void across(int x, int y, int w, int tx, int ty)
{
    int i, in;
    for (i = 0; i < ty; i++) {
        in = abs(2 * i + 1 - ty) * tx / (2 * ty);
        box(x + in, y + i, w - 2 * in, 1);
    }
}

static void down(int x, int y, int h, int tx, int ty)
{
    int i, in;
    for (i = 0; i < tx; i++) {
        in = abs(2 * i + 1 - tx) * ty / (2 * tx);
        box(x + i, y + in, 1, h - 2 * in);
    }
}

static void drawDigit(char c, int x, int y, int w, int h, int tx, int ty)
{
    int b = bars(c), gx = tx / 8 + 1, gy = ty / 8 + 1;
    int half = (h - ty) / 2, ax = x + tx / 2 + gx, aw = w - tx - 2 * gx;
    int uy = y + ty / 2 + gy, uh = half - 2 * gy, ly = uy + half;
    if (b & 1)  across(ax, y, aw, tx, ty);
    if (b & 64) across(ax, y + half, aw, tx, ty);
    if (b & 8)  across(ax, y + 2 * half, aw, tx, ty);
    if (b & 32) down(x, uy, uh, tx, ty);
    if (b & 2)  down(x + w - tx, uy, uh, tx, ty);
    if (b & 16) down(x, ly, uh, tx, ty);
    if (b & 4)  down(x + w - tx, ly, uh, tx, ty);
}

/* widths in hundredths of a digit */
static int cellWidth(char c) { return c == '.' ? 22 : 100; }

static int unitsWide(const struct Reading *q)
{
    const char *p;
    int total = 40 + 25 + 100;                                  /* a small ring and a C, with a gap of 25 after each */
    for (p = q->number; *p; p++) total += cellWidth(*p) + 25;
    return total;
}

/* one number in its own part of the window: top y0, height H. w is how wide a digit is. */
static void drawOne(struct Reading *q, int y0, int H, int w, int flat)
{
    struct RastPort *rp = win->RPort;
    int left = win->BorderLeft, W = win->Width - left - win->BorderRight;
    int textH = rp->TxHeight, room = H - textH * 2 - 8, h = w * 19 / 10 / flat, tx, ty, x, y, n;
    const char *p;
    SetAPen(rp, black);
    box(left, y0, W, H);
    SetAPen(rp, white); SetBPen(rp, black); SetDrMd(rp, JAM2);
    if (w >= 6 && h >= 9) {
        tx = w / 5; if (tx < 1) tx = 1;
        ty = tx / flat; if (ty < 1) ty = 1;
        x = left + (W - w * unitsWide(q) / 100) / 2;
        y = y0 + (room - h) / 2 + 2;
        for (p = q->number; *p; p++) {
            if (*p == '.') box(x, y + h - ty, tx, ty);
            else drawDigit(*p, x, y, w, h, tx, ty);
            x += (cellWidth(*p) + 25) * w / 100;
        }
        n = w * 40 / 100;                                       /* the degree ring, drawn square */
        box(x, y, n, ty / 2 + 1); box(x, y + n / flat - ty / 2 - 1, n, ty / 2 + 1);
        box(x, y, tx / 2 + 1, n / flat); box(x + n - tx / 2 - 1, y, tx / 2 + 1, n / flat);
        x += 65 * w / 100;
        drawDigit('C', x, y, w, h, tx, ty);
    }
    n = strlen(q->status);
    while (n && TextLength(rp, q->status, n) > W - 4) n--;
    Move(rp, left + (W - TextLength(rp, q->status, n)) / 2, y0 + H - textH - 4 + rp->TxBaseline);
    Text(rp, q->status, n);
    strcpy(q->shown, q->number); strcat(q->shown, q->status);
}

/* draws what has changed; everything when all is set, or when the digits need another size */
static void draw(BOOL all)
{
    static int lastW;
    int W = win->Width - win->BorderLeft - win->BorderRight, H = win->Height - win->BorderTop - win->BorderBottom;
    int part = H / count, room = part - win->RPort->TxHeight * 2 - 8, flat, total = 0, w, h, i;
    char both[200];
    /* 640 x 256 has dots twice as tall as wide */
    flat = (scr->Width >= 600 && scr->Height < 350) ? 2 : 1;
    for (i = 0; i < count; i++) if (unitsWide(&reading[i]) > total) total = unitsWide(&reading[i]);
    w = (W - W / 12) * 100 / total;                             /* the same size for both numbers */
    h = w * 19 / 10 / flat;
    if (h > room - room / 8) { h = room - room / 8; w = h * flat * 10 / 19; }
    if (w != lastW) all = TRUE;
    lastW = w;
    for (i = 0; i < count; i++) {
        strcpy(both, reading[i].number); strcat(both, reading[i].status);
        if (all || strcmp(both, reading[i].shown))
            drawOne(&reading[i], win->BorderTop + i * part, i == count - 1 ? H - i * part : part, w, flat);
    }
}

/* news about the connection, for every number that has no reading */
static void say(const char *s)
{
    int i;
    for (i = 0; i < count; i++) if (!reading[i].have) strcpy(reading[i].status, s);
}

/* ---- the broker ---- */

static void hangup(void)
{
    if (sock >= 0) CloseSocket(sock);
    sock = -1; connecting = 0; inLen = 0;
}

static int put(UBYTE *p, const char *s)
{
    int n = strlen(s);
    p[0] = n >> 8; p[1] = n;
    memcpy(p + 2, s, n);
    return n + 2;
}

static void hello(void);

/* asks how the dialling goes; WaitSelect alone does not always tell of a refusal */
static void dialling(void)
{
    int e;
    if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) == 0) { hello(); return; }
    e = Errno();
    if (e == 56) hello();                                       /* already connected */
    else if (e != 36 && e != 37) {                              /* not "in progress" */
        hangup();
        say("No answer from the broker, trying again");
    }
}

static void dial(void)
{
    struct hostent *h;
    LONG yes = 1;
    lastTry = now();
    if (!SocketBase && !(SocketBase = OpenLibrary("bsdsocket.library", 0))) {
        say("The Amiga is not online yet");
        return;
    }
    memset(&addr, 0, sizeof(addr));
    addr.sin_len = sizeof(addr); addr.sin_family = AF_INET; addr.sin_port = htons(PORT);
    if ((addr.sin_addr.s_addr = inet_addr(host)) == INADDR_NONE) {
        if (!(h = gethostbyname(host))) { say("The broker's name was not found"); return; }
        memcpy(&addr.sin_addr, h->h_addr, 4);
    }
    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) { sock = -1; return; }
    IoctlSocket(sock, FIONBIO, (char *)&yes);                   /* the window must go on working while it dials */
    if (reading[0].status[0] != 'N') say("Connecting...");
    connecting = 1;
    dialling();
}

/* the line is open: say hello and ask for the topic */
static void hello(void)
{
    static const UBYTE start[] = { 0, 4, 'M', 'Q', 'T', 'T', 4, 2, 0, 60 };
    static const char hex[] = "0123456789abcdef";
    char id[] = "amiga-shed-00000000";
    UBYTE p[300];
    struct DateStamp d;
    ULONG v;
    int i, k, n, len;
    DateStamp(&d);
    v = (d.ds_Days * 4320000UL + d.ds_Minute * 3000UL + d.ds_Tick) ^ (ULONG)FindTask(NULL);
    for (i = 18; i > 10; i--, v >>= 4) id[i] = hex[v & 15];
    memcpy(p + 2, start, sizeof(start));
    n = 2 + sizeof(start);
    n += put(p + n, id);
    p[0] = 0x10; p[1] = n - 2;
    for (k = 0; k < count; k++) {
        i = n;
        p[n++] = 0x82; n++; p[n++] = 0; p[n++] = k + 1;
        n += put(p + n, reading[k].topic);
        p[n++] = 0;
        len = n - i - 2; p[i + 1] = len;                        /* a topic is under 80 letters, so one byte is enough */
    }
    connecting = 0;
    lastHeard = lastPing = now();
    if (send(sock, p, n, 0) != n) hangup();
}

static void news(struct Reading *q, const char *s, int n)
{
    int i = 0, k = 0;
    q->last = now(); q->have = TRUE;
    if (n < 1 || !(s[0] == '-' || (s[0] >= '0' && s[0] <= '9'))) {
        strcpy(q->number, "--.-");
        strcpy(q->status, q->label); strcat(q->status, ": no reading");
        return;
    }
    while (i < n && s[i] != ' ' && i < 7) { q->number[i] = s[i]; i++; }
    q->number[i] = 0;
    while (i < n && s[i] == ' ') i++;
    while (i < n && k < 7) q->when[k++] = s[i++];
    q->when[k] = 0;
    strcpy(q->status, q->label);
    if (k) { strcat(q->status, ", measured at "); strcat(q->status, q->when); }
}

static void hear(void)
{
    int n = recv(sock, in + inLen, sizeof(in) - inLen, 0), len, head, shift, t, i;
    if (n <= 0) { hangup(); return; }
    inLen += n; lastHeard = now();
    for (;;) {
        for (len = shift = 0, head = 1; ; head++, shift += 7) {
            if (head >= inLen) return;                          /* the length is not all here yet */
            if (head > 4) { hangup(); return; }
            len |= (in[head] & 127) << shift;
            if (!(in[head] & 128)) { head++; break; }
        }
        if (head + len > sizeof(in)) { hangup(); return; }      /* nothing we asked for is this long */
        if (head + len > inLen) return;
        if (in[0] >> 4 == 2 && (len < 2 || in[head + 1])) { hangup(); say("The broker said no"); return; }
        if (in[0] >> 4 == 3 && len >= 2) {
            t = 2 + (in[head] << 8 | in[head + 1]);
            for (i = 0; i < count; i++)
                if (t <= len && t - 2 == strlen(reading[i].topic) && !memcmp(in + head + 2, reading[i].topic, t - 2))
                    news(&reading[i], (char *)in + head + t, len - t);
        }
        inLen -= head + len;
        memmove(in, in + head + len, inLen);
        if (!inLen) return;
    }
}

static void tick(void)
{
    static const UBYTE ping[] = { 0xC0, 0 };
    LONG t = now();
    struct Reading *q;
    if (!host[0] || !reading[0].topic[0]) { say("ShedTemp.settings is missing"); return; }
    for (q = reading; q < reading + count; q++)
        if (q->have && (t - q->last > q->old || t < q->last - 5)) {
            q->have = FALSE;
            strcpy(q->status, q->label); strcat(q->status, ": no new reading");
            if (q->when[0]) { strcat(q->status, " since "); strcat(q->status, q->when); }
            strcpy(q->number, "--.-");
        }
    if (t < lastTry) lastTry = lastHeard = lastPing = t;        /* the clock was set back */
    if (sock < 0) { if (t - lastTry >= RETRY) dial(); return; }
    if (connecting) {
        if (t - lastTry > 20) { hangup(); say("No answer from the broker, trying again"); }
        else dialling();
        return;
    }
    if (t - lastHeard > SILENT) { hangup(); return; }
    if (t - lastPing >= PING) { lastPing = t; if (send(sock, ping, 2, 0) != 2) hangup(); }
}

int main(void)
{
    struct IntuiMessage *m;
    WORD zoom[4];
    ULONG sigs, bit, class;
    BOOL quit = FALSE;
    int sw, sh, code, n;

    readSettings();
    say("Starting...");
    if (!(scr = LockPubScreen(NULL))) return 20;
    black = ObtainBestPen(scr->ViewPort.ColorMap, 0, 0, 0, OBP_Precision, PRECISION_GUI, TAG_DONE);
    white = ObtainBestPen(scr->ViewPort.ColorMap, ~0UL, ~0UL, ~0UL, OBP_Precision, PRECISION_GUI, TAG_DONE);
    sw = scr->Width; sh = scr->Height;
    zoom[0] = zoom[1] = 0; zoom[2] = sw; zoom[3] = sh;          /* the zoom gadget fills the screen */
    win = OpenWindowTags(NULL, WA_PubScreen, (ULONG)scr, WA_Title, (ULONG)"Shed temperature",
        WA_Left, sw / 5, WA_Top, sh / 5, WA_Width, sw * 3 / 5, WA_Height, sh * 3 / 5,
        WA_MinWidth, 160, WA_MinHeight, 70, WA_MaxWidth, ~0, WA_MaxHeight, ~0, WA_Zoom, (ULONG)zoom,
        WA_CloseGadget, TRUE, WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_SizeGadget, TRUE, WA_SizeBBottom, TRUE,
        WA_Activate, TRUE, WA_SmartRefresh, TRUE,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_NEWSIZE | IDCMP_REFRESHWINDOW | IDCMP_VANILLAKEY, TAG_DONE);
    if (win) {
        bit = 1UL << win->UserPort->mp_SigBit;
        draw(TRUE);
        while (!quit) {
            tick();
            draw(FALSE);
            sigs = bit | SIGBREAKF_CTRL_C;
            if (sock >= 0) {                                    /* WaitSelect with no socket may never return */
                struct timeval t;
                fd_set r, w;
                t.tv_secs = 1; t.tv_micro = 0;
                FD_ZERO(&r); FD_ZERO(&w);
                if (connecting) FD_SET(sock, &w); else FD_SET(sock, &r);
                n = WaitSelect(sock + 1, &r, &w, NULL, &t, &sigs);
                if (n < 0) { hangup(); Delay(10); sigs = SetSignal(0, 0); }
                else if (n > 0) { if (connecting) dialling(); else hear(); }
            } else { Delay(10); sigs = SetSignal(0, SIGBREAKF_CTRL_C); }
            if (sigs & SIGBREAKF_CTRL_C) quit = TRUE;
            while ((m = (struct IntuiMessage *)GetMsg(win->UserPort))) {
                class = m->Class; code = m->Code;
                ReplyMsg((struct Message *)m);
                if (class == IDCMP_CLOSEWINDOW || (class == IDCMP_VANILLAKEY && code == 27)) quit = TRUE;
                else if (class == IDCMP_REFRESHWINDOW) { BeginRefresh(win); draw(TRUE); EndRefresh(win, TRUE); }
                else if (class == IDCMP_NEWSIZE) { draw(TRUE); RefreshWindowFrame(win); }
            }
        }
        hangup();
        CloseWindow(win);
    }
    if (black >= 0) ReleasePen(scr->ViewPort.ColorMap, black);
    if (white >= 0) ReleasePen(scr->ViewPort.ColorMap, white);
    UnlockPubScreen(NULL, scr);
    if (SocketBase) CloseLibrary(SocketBase);
    return 0;
}
