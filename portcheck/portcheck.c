/* PortCheck: why does the USB modem not answer? Run it on THEA1200 (or in Amiberry).
   It asks the emulator which serial port it uses, and the Linux underneath what it can see.
   It changes nothing unless you say yes at the end, and then only until the Amiga is switched off. The report is also saved as PortCheck.txt beside it. */
#include <exec/types.h>
#include <exec/libraries.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
typedef ULONG Tag;         /* the Kickstart 1.3 headers do not have it */
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <proto/bsdsocket.h>
#include <string.h>

/* The emulator's own call, the same one AmiQuit uses. It is normally at F0FF60, and
   uae.resource says where it really is. Its first word is A0xx, where xx differs between
   versions of the emulator, or 4EB9. */
typedef ULONG (*Emu)(ULONG, ULONG, ULONG, ULONG, ULONG, ULONG);
static Emu emu;
#define EMU_CONFIG 82
#define HOST_OPEN  90
#define HOST_READ  91
#define HOST_CLOSE 93

static BPTR win, file;
static char out[2048];

static void say(const char *s)
{
    LONG n = strlen(s);
    Write(win, (APTR)s, n);
    if (file) Write(file, (APTR)s, n);
}

static void sayHex(ULONG v)
{
    char t[9];
    int i;
    for (i = 7; i >= 0; i--, v >>= 4) t[i] = "0123456789ABCDEF"[v & 15];
    t[8] = 0;
    say(t);
}

static BOOL findEmulator(void)
{
    UBYTE *res = (UBYTE *)OpenResource((STRPTR)"uae.resource");
    ULONG at = 0xF0FF60;
    UWORD w;

    if (res) {
        ULONG base = *(ULONG *)(res + sizeof(struct Library) + 8);
        if (base && !(base & 0xFFFF)) at = base + 0xFF60;
    }
    w = *(volatile UWORD *)at;
    say("0. Emulator: "); say(res ? "found" : "no uae.resource"); say(", call at ");
    sayHex(at); say(" = "); sayHex(w); say("\n");
    emu = (Emu)at;
    return (w & 0xF000) == 0xA000 || (res && w == 0x4EB9);
}

static void setting(const char *name)
{
    char v[256];
    v[0] = 0;
    emu(EMU_CONFIG, 0xFFFFFFFF, (ULONG)name, 0, (ULONG)v, sizeof(v));   /* start a search */
    v[0] = 0;
    emu(EMU_CONFIG, 0, (ULONG)name, 0, (ULONG)v, sizeof(v));            /* first answer */
    v[sizeof(v) - 1] = 0;
    say("  "); say(name); say(" = "); say(v[0] ? v : "(nothing)"); say("\n");
}

/* Every setting goes into the report file, but not on the screen. */
static void allSettings(void)
{
    static char v[512];
    LONG i;
    if (!file) return;
    Write(file, "\nAll the emulator's settings\n", 29);
    emu(EMU_CONFIG, 0xFFFFFFFF, (ULONG)"*", 0, (ULONG)v, sizeof(v));
    for (i = 0; i < 2000; i++) {
        v[0] = 0;
        if (emu(EMU_CONFIG, i, (ULONG)"*", 0, (ULONG)v, sizeof(v)) != 0xFFFFFFFF) break;
        v[sizeof(v) - 1] = 0;
        Write(file, v, strlen(v));
        Write(file, "\n", 1);
    }
    say("  (all "); { char t[6]; int k = 5; LONG n = i; t[5] = 0; do { t[--k] = '0' + n % 10; n /= 10; } while (n && k); say(t + k); }
    say(" settings are in the saved report)\n");
}

/* Runs one question on the Linux side. END marks the last line of the answer. */
static BOOL ask(const char *title, const char *cmd)
{
    ULONG h = emu(HOST_OPEN, (ULONG)cmd, 0, 0, 0, 0);
    LONG n, got = 0;
    int tries;
    char *end = NULL;

    say(title); say("\n");
    if (h == 0 || h == 0xFFFFFFFF) { say("  (the emulator does not allow this question)\n"); return FALSE; }
    for (tries = 0; tries < 40 && !end; tries++) {
        n = (LONG)emu(HOST_READ, h, (ULONG)(out + got), sizeof(out) - 1 - got, 0, 0);
        if (n > 0) {
            got += n;
            out[got] = 0;
            end = strstr(out, "#END");
            if (got >= (LONG)sizeof(out) - 1) break;
        } else {
            if (n < 0) break;
            Delay(10);
        }
    }
    emu(HOST_CLOSE, h, 0, 0, 0, 0);
    if (end) *end = 0;
    out[got] = 0;
    {   /* the answer comes from a terminal, so drop its extra returns */
        char *r = out, *w = out;
        do { if (*r != '\r') *w++ = *r; } while (*r++);
    }
    say(got && out[0] ? out : "  (no answer)\n");
    return TRUE;
}
#define Q(s) s " 2>&1 | head -12 | cut -c1-74 | sed 's/^/  /'; echo '#END'; sleep 3"

static void sayNumber(ULONG n)
{
    char t[12];
    int i = 11;
    t[i] = 0;
    do { t[--i] = '0' + n % 10; n /= 10; } while (n);
    say(t + i);
}

struct Library *SocketBase;

static void sayAddress(ULONG a)
{
    int i;
    for (i = 24; i >= 0; i -= 8) { sayNumber(a >> i & 255); if (i) say("."); }
}

/* Connects to 1.1.1.1 by number, so no name lookup is needed. A datagram "connection" sends
   nothing: it only asks which of our own addresses would be used. Returns 0 or an error number. */
static LONG reach(LONG type, ULONG *own)
{
    struct sockaddr_in to;
    LONG len = sizeof(to), err = 0, s = socket(AF_INET, type, 0);
    if (s < 0) return Errno();
    memset(&to, 0, sizeof(to));
    to.sin_len = sizeof(to);
    to.sin_family = AF_INET;
    to.sin_port = 80;
    to.sin_addr.s_addr = 0x01010101;
    if (connect(s, (struct sockaddr *)&to, sizeof(to)) < 0) err = Errno();
    else if (own) { getsockname(s, (struct sockaddr *)&to, &len); *own = to.sin_addr.s_addr; }
    CloseSocket(s);
    return err;
}

/* Networking comes from the emulator (bsdsocket_emu). Internet also needs the machine itself to be online. */
static void results(void)
{
    ULONG own = 0;
    LONG err;
    say("A. Extra memory: "); sayNumber(AvailMem(MEMF_FAST | MEMF_TOTAL) >> 10); say(" KB\n");
    SocketBase = OpenLibrary((STRPTR)"bsdsocket.library", 0);
    say("B. Networking: "); say(SocketBase ? "YES\n" : "no\n");
    if (!SocketBase) return;
    say("C. This machine's address: ");
    err = reach(SOCK_DGRAM, &own);
    if (err) { say("none, error "); sayNumber(err); } else sayAddress(own);
    say("\nD. Internet by number (can take a minute): ");
    err = reach(SOCK_STREAM, NULL);
    if (err) { say("no, error "); sayNumber(err); } else say("YES");
    say("\nE. Internet by name (can take a minute): ");
    say(gethostbyname((STRPTR)"example.com") ? "YES\n" : "no\n");
    CloseLibrary(SocketBase);
}

int main(int argc, char **argv)
{
    static char change[128];
    char key = 0;
    win = Open("CON:0/12/640/240/PortCheck", MODE_NEWFILE);
    if (!win) return 20;
    file = Open("PROGDIR:PortCheck.txt", MODE_NEWFILE);
    results();
    if (!findEmulator()) {
        say("The emulator's call was not found, so nothing more can be checked.\n");
        goto end;
    }
    say("1. The emulator's settings\n");
    setting("serial_port");
    setting("serial_on_demand");
    setting("config_description");              /* these two are in the stick's file, to compare */
    setting("fastmem_size");
    setting("amiberry.drawbridge_detect");
    allSettings();
    if (ask("2. Linux version", Q("uname -srm")) ) {
        ask("3. Serial ports on USB", Q("ls -l /dev/ttyUSB* /dev/ttyACM*"));
        ask("4. USB devices (the board is 1a86 7523)",
            Q("for d in /sys/bus/usb/devices/*/idVendor; do p=${d%/*}; echo $(cat $d) $(cat $p/idProduct) $(cat $p/product 2>/dev/null); done"));
        ask("5. Serial drivers in use", Q("grep -i usb /proc/tty/drivers"));
        ask("6. Drivers for this board (ch341) that it has",
            Q("(find /lib/modules -name 'ch34*'; ls -d /sys/bus/usb/drivers/ch34*; zcat /proc/config.gz | grep -E 'CH341|USB_SERIAL=')"));
        ask("7. May the emulator use the port?", Q("id"));
    }
    /* PortCheck SET [port] does it without asking, for tests */
    if (argc < 2) {
        say("\nTry to switch the modem port on now? It lasts until you switch off.\nType y and Return, or just Return for no: ");
        Read(win, &key, 1);
        if (key != '\n') { char c = key; while (c != '\n' && Read(win, &c, 1) == 1) ; }
    }
    if (argc > 1 || key == 'y' || key == 'Y') {
        strcpy(change, "serial_port ");
        strcat(change, argc > 2 ? argv[2] : "/dev/ttyUSB0");
        emu(EMU_CONFIG, 0xFFFFFFFF, (ULONG)change, 0, 0, 0);
        Delay(100);
        say("8. After asking for it\n");
        setting("serial_port");
        say("If it shows /dev/ttyUSB0, open Dial now and choose Check modem.\n");
    }
end:
    if (file) { Close(file); file = 0; say("\nSaved as PortCheck.txt.\n"); }
    say("Press Return to close.\n");
    Read(win, &key, 1);
    Close(win);
    return 0;
}
