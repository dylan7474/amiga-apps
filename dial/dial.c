/* Dial: a small terminal for a modem on the serial port.
   Uses only calls from Kickstart 1.3, so it is meant for an A500 as well as an A1200. */
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/io.h>
#include <devices/serial.h>
#include <devices/conunit.h>
#include <intuition/intuition.h>
#include <workbench/startup.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <string.h>

#define BAUD 9600

struct IntuitionBase *IntuitionBase;

static struct Window *win;
static struct MsgPort *serPort, *conPort, *conReadPort;
static struct IOExtSer *serRead, *serWrite;
static struct IOStdReq *conWrite, *conRead;
static BOOL serOpen, conOpen, serBusy, conBusy;
static UBYTE serByte, conByte, buf[512];

/* ---- menus: Kickstart 1.3 style ---- */
#define TXT(s) { 0, 1, JAM1, 2, 1, NULL, (UBYTE *)s, NULL }
enum { M_CHECK, M_PING, M_CALL, M_HANGUP, M_TEST, M_CLEAR, M_QUIT, ITEMS };
static struct IntuiText labels[ITEMS] = {
    TXT("Check modem"), TXT("Ping..."), TXT("Call an address..."), TXT("Hang up"),
    TXT("Test the line"), TXT("Clear window"), TXT("Quit")
};
static const UBYTE keys[ITEMS] = "KPAHTLQ";

/* The phone book is the file Dial.book beside the program: one "Name|host:port" on each line. */
#define ENTRIES 20
static const char firstBook[] =
    "Telehack|telehack.com:23\n"
    "Level 29 BBS|bbs.fozztexx.com:23\n"
    "Retrocampus BBS|bbs.retrocampus.com:23\n"
    "20 For Beers BBS|20forbeers.com:1337\n"
    "Dark Realms BBS|darkrealms.ca:23\n"
    "Star Wars film|towel.blinkenlights.nl:23\n"
    "Discworld game|discworld.starturtle.net:4242\n"
    "Chess club|freechess.org:5000\n"
    "DX cluster GB7DJK|gb7djk.dxcluster.net:7300\n"
    "DX cluster VE7CC|dxc.ve7cc.net:23\n";
static char book[2048];
static char *numbers[ENTRIES];
static struct IntuiText names[ENTRIES];
static struct MenuItem items[ITEMS], entries[ENTRIES];
static struct Menu bookMenu = { NULL, 74, 0, 90, 10, MENUENABLED, (BYTE *)"Phone book", entries };
static struct Menu menu = { &bookMenu, 4, 0, 60, 10, MENUENABLED, (BYTE *)"Modem", items };

/* What the keys and the modem's answers are being used for */
static enum { TERMINAL, ASK_PING, ASK_CALL } mode;
static char typed[80], heard[80];
static int ntyped, nheard;
static BOOL inCall, testing, counting;
static int testNo;
static const struct { WORD cps, size; } tests[] = { {960, 16}, {960, 1}, {960, 64}, {3840, 16}, {11520, 64} };
#define TESTS 5
#define SHOWN 10
static LONG got, missing, lastGroup, best, gaps[SHOWN];     /* what the running test has found */
static int ngaps, ngroup, lineErrors, lastError;
static UBYTE group[4];

static struct NewWindow nw = {
    0, 12, 640, 188, -1, -1,
    CLOSEWINDOW | MENUPICK,
    WINDOWCLOSE | WINDOWDRAG | WINDOWDEPTH | WINDOWSIZING | SMART_REFRESH | ACTIVATE,
    NULL, NULL, (UBYTE *)"Dial", NULL, NULL, 320, 80, -1, -1, WBENCHSCREEN
};

static void show(const UBYTE *s, LONG n)
{
    conWrite->io_Command = CMD_WRITE;
    conWrite->io_Data = (APTR)s;
    conWrite->io_Length = n;
    DoIO((struct IORequest *)conWrite);
}
static void say(const char *s) { show((const UBYTE *)s, strlen(s)); }

static void sayNumber(LONG n)
{
    char t[12];
    int i = 11;
    BOOL neg = n < 0;
    if (neg) n = -n;
    t[i] = 0;
    do { t[--i] = '0' + n % 10; n /= 10; } while (n);
    if (neg) t[--i] = '-';
    say(t + i);
}

static void toModem(const char *s, LONG n)
{
    if (!serOpen) return;
    serWrite->IOSer.io_Command = CMD_WRITE;
    serWrite->IOSer.io_Data = (APTR)s;
    serWrite->IOSer.io_Length = n;
    DoIO((struct IORequest *)serWrite);
}
static void command(const char *s) { toModem(s, strlen(s)); }

static void sayTo(LONG n)                       /* a number to the modem */
{
    char t[12];
    int i = 11;
    t[i] = 0;
    do { t[--i] = '0' + n % 10; n /= 10; } while (n);
    command(t + i);
}
static void commandNumber(const char *s, LONG n) { command(s); sayTo(n); command("\r"); }

static void hangUp(void)                        /* needs a second of silence each side */
{
    if (inCall) { Delay(60); command("+++"); Delay(75); }
    command("ATH0\r");
    inCall = FALSE;
    Delay(25);
}

static void call(const char *where)
{
    if (inCall) hangUp();
    command("ATDT\""); command(where); command("\"\r");
}

/* ---- line test: the modem sends numbered groups Aaaa, Aaab, Aaac... so we can see what is missing ---- */
static void nextTest(void)
{
    got = missing = 0; lastGroup = -2; ngaps = ngroup = lineErrors = lastError = 0;
    counting = FALSE;
    command("AT+TEST="); sayTo(tests[testNo].cps); command(","); sayTo(tests[testNo].size); command("\r");
}

/* The gap in front of a group is where it should be, less what has arrived. Two groups
   in a row must agree, because the ends of a gap can look like a group by accident. */
static void letter(UBYTE c)
{
    LONG g, lost;
    got++;
    if (c >= 'A' && c <= 'Z') ngroup = 0;
    else if (!ngroup) return;                   /* the rest of a broken group */
    group[ngroup++] = c;
    if (ngroup < 4) return;
    ngroup = 0;
    g = ((group[1] - 'a') * 26 + group[2] - 'a') * 26 + group[3] - 'a';
    lost = g * 4 + 4 - got;
    if (g == lastGroup + 1 && lost > missing) {
        if (ngaps < SHOWN) gaps[ngaps] = lost - missing;
        ngaps++;
        missing = lost;
    }
    lastGroup = g;
}

static void testDone(void)
{
    int i;
    missing = 8192 - got;
    sayNumber(tests[testNo].cps * 10L); say(" baud, packets of "); sayNumber(tests[testNo].size); say(": ");
    if (!missing) { say("nothing lost\r\n"); if (tests[testNo].cps > best) best = tests[testNo].cps; }
    else {
        sayNumber(missing); say(" lost in "); sayNumber(ngaps); say(" gaps:");
        for (i = 0; i < ngaps && i < SHOWN; i++) { say(" "); sayNumber(gaps[i]); }
        say("\r\n");
    }
    if (lineErrors) { say("   The Amiga reported "); sayNumber(lineErrors); say(" errors, the last was "); sayNumber(lastError); say("\r\n"); }
    if (++testNo < TESTS) { nextTest(); return; }
    testing = FALSE;
    if (best) { commandNumber("AT+SPEED=", best); }
    say("Test finished.\r\n");
}

/* Follows the modem's answers: are we in a call, and how is the test going? */
static void listen(const UBYTE *s, LONG n)
{
    while (n--) {
        UBYTE c = *s++;
        if (testing && c == '<') { counting = TRUE; continue; }
        if (counting && ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))) letter(c);
        if (counting && c == '>') counting = FALSE;
        if (c != '\r' && c != '\n') { if (nheard < (int)sizeof(heard) - 1) heard[nheard++] = c; continue; }
        heard[nheard] = 0; nheard = 0;
        if (!strncmp(heard, "CONNECT ", 8)) inCall = TRUE;
        else if (!strcmp(heard, "NO CARRIER")) inCall = FALSE;
        else if (testing && !strcmp(heard, "OK")) testDone();
        else if (testing && !strcmp(heard, "ERROR")) { testing = counting = FALSE; say("This modem has no line test.\r\n"); }
    }
}

static void askSerial(void)
{
    serRead->IOSer.io_Command = CMD_READ;
    serRead->IOSer.io_Data = &serByte;
    serRead->IOSer.io_Length = 1;
    SendIO((struct IORequest *)serRead);
    serBusy = TRUE;
}

static void askKey(void)
{
    conRead->io_Command = CMD_READ;
    conRead->io_Data = &conByte;
    conRead->io_Length = 1;
    SendIO((struct IORequest *)conRead);
    conBusy = TRUE;
}

/* Bulletin boards use two things that the Amiga's text window does differently:
   - save and restore the cursor (ESC 7, ESC 8, ESC [s, ESC [u): it has no such codes
   - "999 to the right" (ESC [999C) to find the edge: it carries on down to the last line
   So those are done here and the rest is passed on. */
static void showRemote(const UBYTE *s, LONG n)
{
    static UBYTE held[8], out[sizeof(buf) + 8];
    static int nheld;                           /* start of a code, perhaps from the last call */
    static WORD x, y;
    struct ConUnit *cu = (struct ConUnit *)conWrite->io_Unit;
    LONG o = 0;
    int i;

    while (n--) {
        UBYTE c = *s++;
        BOOL save = (nheld == 1 && c == '7') || (nheld == 2 && c == 's');
        BOOL restore = (nheld == 1 && c == '8') || (nheld == 2 && c == 'u');
        BOOL right = nheld > 2 && c == 'C';
        if (save || restore || right) {
            if (o) show(out, o);
            if (save) { x = cu->cu_XCCP; y = cu->cu_YCCP; }
            if (restore) { say("\033["); sayNumber(y + 1); say(";"); sayNumber(x + 1); say("H"); }
            if (right) {
                LONG by = 0, room = cu->cu_XMax - cu->cu_XCCP;
                for (i = 2; i < nheld; i++) by = by * 10 + held[i] - '0';
                if (by > room) by = room;
                if (by > 0) { say("\033["); sayNumber(by); say("C"); }
            }
            o = nheld = 0;
            continue;
        }
        if ((nheld == 1 && c == '[') || (nheld >= 2 && nheld < (int)sizeof(held) && c >= '0' && c <= '9')) {
            held[nheld++] = c;
            continue;
        }
        for (i = 0; i < nheld; i++) out[o++] = held[i];
        nheld = 0;
        if (c == 033) held[nheld++] = c;
        else out[o++] = c;
        if (o >= (LONG)(sizeof(out) - sizeof(held)) - 1) { show(out, o); o = 0; }
    }
    if (o) show(out, o);
}

/* One byte has arrived: show it with everything else that is waiting. */
static void fromModem(void)
{
    LONG n = 0, more;
    WaitIO((struct IORequest *)serRead);
    serBusy = FALSE;
    if (serRead->IOSer.io_Error == 0) buf[n++] = serByte;
    else { lineErrors++; lastError = serRead->IOSer.io_Error; }
    serWrite->IOSer.io_Command = SDCMD_QUERY;
    DoIO((struct IORequest *)serWrite);
    more = serWrite->IOSer.io_Actual;
    if (more > (LONG)sizeof(buf) - 1) more = sizeof(buf) - 1;
    if (more > 0) {
        serWrite->IOSer.io_Command = CMD_READ;
        serWrite->IOSer.io_Data = buf + n;
        serWrite->IOSer.io_Length = more;
        DoIO((struct IORequest *)serWrite);
        n += serWrite->IOSer.io_Actual;
        if (serWrite->IOSer.io_Error) { lineErrors++; lastError = serWrite->IOSer.io_Error; }
    }
    if (n && !testing) showRemote(buf, n);      /* the test only shows its results */
    askSerial();
    if (n) listen(buf, n);
}

static void fromKeys(void)
{
    WaitIO((struct IORequest *)conRead);
    conBusy = FALSE;
    if (mode != TERMINAL) {                     /* typing an address for Ping or Call */
        if (conByte == 13) {
            typed[ntyped] = 0;
            say("\r\n");
            if (ntyped && mode == ASK_CALL) call(typed);
            else if (ntyped) { command("AT+PING\""); command(typed); command("\"\r"); }
            mode = TERMINAL;
        } else if (conByte == 27) { say("\r\n"); mode = TERMINAL; }
        else if (conByte == 8 || conByte == 127) { if (ntyped) { ntyped--; say("\b \b"); } }
        else if (conByte > ' ' && conByte < 127 && conByte != '"' && ntyped < (int)sizeof(typed) - 1) {
            typed[ntyped++] = conByte;
            show(&conByte, 1);
        }
        askKey();
        return;
    }
    /* The Amiga starts cursor keys with one byte, 9B. Other computers expect ESC [ */
    if (conByte == 0x9B) toModem("\033[", 2);
    else toModem((char *)&conByte, 1);
    askKey();
}

static void openSerial(void)
{
    BYTE err;
    serRead->io_SerFlags = SERF_XDISABLED | SERF_SHARED;
    err = OpenDevice((STRPTR)"serial.device", 0, (struct IORequest *)serRead, 0);
    if (err) {
        say("The serial port did not open. Error ");
        sayNumber(err);
        say("\r\n");
        return;
    }
    serRead->io_Baud = BAUD;
    serRead->io_RBufLen = 16384;
    serRead->io_ReadLen = serRead->io_WriteLen = 8;
    serRead->io_StopBits = 1;
    serRead->io_SerFlags = SERF_XDISABLED | SERF_SHARED;
    serRead->IOSer.io_Command = SDCMD_SETPARAMS;
    if (DoIO((struct IORequest *)serRead)) {
        say("The serial port refused the settings. Error ");
        sayNumber(serRead->IOSer.io_Error);
        say("\r\n");
    }
    *serWrite = *serRead;                       /* a second request for the same port */
    serWrite->IOSer.io_Message.mn_ReplyPort = conPort;
    serOpen = TRUE;
    say("Ready. Hold the right mouse button for the menus. Check modem should say OK.\r\n");
    askSerial();
}

static void ask(int what, const char *question)
{
    if (inCall && what == ASK_PING) hangUp();   /* the modem cannot ping during a call */
    ntyped = 0;
    mode = what;
    say("\r\n"); say(question);
}

static BOOL menuPick(UWORD code)
{
    while (code != MENUNULL) {
        struct MenuItem *it = ItemAddress(&menu, code);
        if (testing) say("\r\nWait for the line test to finish.\r\n");
        else if (MENUNUM(code) == 1) { mode = TERMINAL; call(numbers[ITEMNUM(code)]); }
        else switch (ITEMNUM(code)) {
        case M_CHECK:    command("AT\r"); break;
        case M_PING:     ask(ASK_PING, "Ping which address? (for example bbc.co.uk) "); break;
        case M_CALL:     ask(ASK_CALL, "Call which address? (for example telehack.com:23) "); break;
        case M_HANGUP:   hangUp(); break;
        case M_TEST:
            if (inCall) hangUp();
            say("\r\nTesting. This takes about 40 seconds.\r\n");
            testing = TRUE; testNo = 0; best = 0;
            nextTest();
            break;
        case M_CLEAR:    say("\014"); break;
        }
        if (MENUNUM(code) == 0 && ITEMNUM(code) == M_QUIT) return FALSE;
        code = it->NextSelect;
    }
    return TRUE;
}

/* Reads Dial.book, or makes it the first time. Returns the number of entries. */
static int openBook(void)
{
    extern struct WBStartup *_WBenchMsg;
    BPTR f, old = 0;
    LONG n = 0;
    int count = 0;
    char *p;

    if (_WBenchMsg) old = CurrentDir(_WBenchMsg->sm_ArgList->wa_Lock);      /* the program's drawer */
    if ((f = Open("Dial.book", MODE_OLDFILE))) { n = Read(f, book, sizeof(book) - 1); Close(f); }
    else if ((f = Open("Dial.book", MODE_NEWFILE))) { Write(f, (APTR)firstBook, sizeof(firstBook) - 1); Close(f); }
    if (_WBenchMsg) CurrentDir(old);
    if (n <= 0) strcpy(book, firstBook); else book[n] = 0;
    for (p = book; *p && count < ENTRIES;) {
        char *line = p, *bar;
        while (*p && *p != '\n') p++;
        if (*p) *p++ = 0;
        if ((bar = strchr(line, '\r'))) *bar = 0;
        if (!(bar = strchr(line, '|')) || !bar[1]) continue;
        *bar = 0;
        if (bar - line > 24) line[24] = 0;
        names[count].FrontPen = 0; names[count].BackPen = 1; names[count].DrawMode = JAM1;
        names[count].LeftEdge = 2; names[count].TopEdge = 1;
        names[count].IText = (UBYTE *)line;
        numbers[count++] = bar + 1;
    }
    return count;
}

static struct MsgPort *newPort(void)            /* CreateMsgPort needs Kickstart 2 */
{
    struct MsgPort *p = AllocMem(sizeof(*p), MEMF_PUBLIC | MEMF_CLEAR);
    BYTE sig;
    if (!p) return NULL;
    if ((sig = AllocSignal(-1)) < 0) { FreeMem(p, sizeof(*p)); return NULL; }
    p->mp_Node.ln_Type = NT_MSGPORT;
    p->mp_Flags = PA_SIGNAL;
    p->mp_SigBit = sig;
    p->mp_SigTask = FindTask(NULL);
    p->mp_MsgList.lh_Head = (struct Node *)&p->mp_MsgList.lh_Tail;
    p->mp_MsgList.lh_TailPred = (struct Node *)&p->mp_MsgList.lh_Head;
    return p;
}
static void freePort(struct MsgPort *p)
{
    if (p) { FreeSignal(p->mp_SigBit); FreeMem(p, sizeof(*p)); }
}
static void *newIO(struct MsgPort *p, LONG size)
{
    struct IORequest *io = AllocMem(size, MEMF_PUBLIC | MEMF_CLEAR);
    if (io) {
        io->io_Message.mn_Node.ln_Type = NT_REPLYMSG;
        io->io_Message.mn_ReplyPort = p;
        io->io_Message.mn_Length = size;
    }
    return io;
}

int main(void)
{
    BOOL run = TRUE;
    int i, count;

    IntuitionBase = (struct IntuitionBase *)OpenLibrary((STRPTR)"intuition.library", 33);
    if (!IntuitionBase) return 20;
    serPort = newPort(); conPort = newPort(); conReadPort = newPort();
    if (!serPort || !conPort || !conReadPort) goto end;
    serRead = newIO(serPort, sizeof(*serRead));
    serWrite = newIO(conPort, sizeof(*serWrite));
    conWrite = newIO(conPort, sizeof(*conWrite));
    conRead = newIO(conReadPort, sizeof(*conRead));
    if (!serRead || !serWrite || !conWrite || !conRead) goto end;
    if (!(win = OpenWindow(&nw))) goto end;

    for (i = 0; i < ITEMS; i++) {
        items[i].NextItem = i + 1 < ITEMS ? &items[i + 1] : NULL;
        items[i].TopEdge = i * 11;
        items[i].Width = 210; items[i].Height = 11;
        items[i].Flags = ITEMTEXT | ITEMENABLED | HIGHCOMP | COMMSEQ;
        items[i].ItemFill = &labels[i];
        items[i].Command = keys[i];
    }
    count = openBook();
    for (i = 0; i < count; i++) {
        entries[i].NextItem = i + 1 < count ? &entries[i + 1] : NULL;
        entries[i].TopEdge = i * 11;
        entries[i].Width = 220; entries[i].Height = 11;
        entries[i].Flags = ITEMTEXT | ITEMENABLED | HIGHCOMP;
        entries[i].ItemFill = &names[i];
    }
    if (!count) menu.NextMenu = NULL;
    SetMenuStrip(win, &menu);

    conWrite->io_Data = win;
    conWrite->io_Length = sizeof(*win);
    if (OpenDevice((STRPTR)"console.device", 0, (struct IORequest *)conWrite, 0)) goto end;
    conOpen = TRUE;
    conRead->io_Device = conWrite->io_Device;
    conRead->io_Unit = conWrite->io_Unit;
    askKey();
    openSerial();

    while (run) {
        struct IntuiMessage *m;
        ULONG got = Wait(1L << win->UserPort->mp_SigBit | 1L << serPort->mp_SigBit | 1L << conReadPort->mp_SigBit);
        (void)got;
        if (serBusy && CheckIO((struct IORequest *)serRead)) fromModem();
        if (conBusy && CheckIO((struct IORequest *)conRead)) fromKeys();
        while (run && (m = (struct IntuiMessage *)GetMsg(win->UserPort))) {
            ULONG class = m->Class;
            UWORD code = m->Code;
            ReplyMsg((struct Message *)m);
            if (class == CLOSEWINDOW) run = FALSE;
            if (class == MENUPICK) run = menuPick(code);
        }
    }

end:
    if (serBusy) { AbortIO((struct IORequest *)serRead); WaitIO((struct IORequest *)serRead); }
    if (serOpen) CloseDevice((struct IORequest *)serRead);
    if (conBusy) { AbortIO((struct IORequest *)conRead); WaitIO((struct IORequest *)conRead); }
    if (conOpen) CloseDevice((struct IORequest *)conWrite);
    if (win) { ClearMenuStrip(win); CloseWindow(win); }
    if (conRead) FreeMem(conRead, sizeof(*conRead));
    if (conWrite) FreeMem(conWrite, sizeof(*conWrite));
    if (serWrite) FreeMem(serWrite, sizeof(*serWrite));
    if (serRead) FreeMem(serRead, sizeof(*serRead));
    freePort(conReadPort); freePort(conPort); freePort(serPort);
    CloseLibrary((struct Library *)IntuitionBase);
    return 0;
}
