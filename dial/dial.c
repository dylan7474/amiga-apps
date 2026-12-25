/* Dial: a small terminal for a modem on the serial port.
   Uses only calls from Kickstart 1.3, so it is meant for an A500 as well as an A1200. */
#include <exec/types.h>
#include <exec/memory.h>
#include <exec/io.h>
#include <devices/serial.h>
#include <devices/conunit.h>
#include <intuition/intuition.h>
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
enum { M_CHECK, M_TELEHACK, M_HANGUP, M_CLEAR, M_QUIT, ITEMS };
static struct IntuiText labels[ITEMS] = {
    TXT("Check modem"), TXT("Dial Telehack"), TXT("Hang up"), TXT("Clear window"), TXT("Quit")
};
static const UBYTE keys[ITEMS] = "KTHLQ";
static struct MenuItem items[ITEMS];
static struct Menu menu = { NULL, 4, 0, 60, 10, MENUENABLED, (BYTE *)"Modem", items };

static struct NewWindow nw = {
    0, 12, 640, 188, -1, -1,
    CLOSEWINDOW | MENUPICK,
    WINDOWCLOSE | WINDOWDRAG | WINDOWDEPTH | WINDOWSIZING | SMART_REFRESH | ACTIVATE,
    NULL, NULL, (UBYTE *)"Dial - 9600 baud", NULL, NULL, 320, 80, -1, -1, WBENCHSCREEN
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
    }
    if (n) showRemote(buf, n);
    askSerial();
}

static void fromKeys(void)
{
    WaitIO((struct IORequest *)conRead);
    conBusy = FALSE;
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
    say("Serial port open at 9600. Choose Check modem from the menu: it should say OK.\r\n");
    askSerial();
}

static BOOL menuPick(UWORD code)
{
    while (code != MENUNULL) {
        struct MenuItem *it = ItemAddress(&menu, code);
        switch (ITEMNUM(code)) {
        case M_CHECK:    command("AT\r"); break;
        case M_TELEHACK: command("ATDT\"telehack.com:23\"\r"); break;
        case M_HANGUP:                          /* needs a second of silence each side */
            Delay(60); command("+++"); Delay(75); command("ATH0\r"); break;
        case M_CLEAR:    say("\014"); break;
        case M_QUIT:     return FALSE;
        }
        code = it->NextSelect;
    }
    return TRUE;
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
    int i;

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
        items[i].Width = 180; items[i].Height = 11;
        items[i].Flags = ITEMTEXT | ITEMENABLED | HIGHCOMP | COMMSEQ;
        items[i].ItemFill = &labels[i];
        items[i].Command = keys[i];
    }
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
