/* PortCheck: why does the USB modem not answer? Run it on THEA1200 (or in Amiberry).
   It asks the emulator which serial port it uses, and the Linux underneath what it can see.
   It only looks: it changes no settings. The report is also saved as PortCheck.txt beside it. */
#include <exec/types.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <string.h>

/* The emulator's own call, the same one AmiQuit uses. */
#define TRAP 0xF0FF60
typedef ULONG (*Emu)(ULONG, ULONG, ULONG, ULONG, ULONG, ULONG);
#define emu ((Emu)TRAP)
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

int main(void)
{
    char key;
    win = Open("CON:0/12/640/240/PortCheck", MODE_NEWFILE);
    if (!win) return 20;
    if (*(volatile UWORD *)TRAP != 0xA00E) {
        say("This Amiga is not an emulator, so there is nothing to check here.\n");
        goto end;
    }
    file = Open("PROGDIR:PortCheck.txt", MODE_NEWFILE);
    say("1. The emulator's settings\n");
    setting("serial_port");
    if (ask("2. Linux version", Q("uname -srm")) ) {
        ask("3. Serial ports on USB", Q("ls -l /dev/ttyUSB* /dev/ttyACM*"));
        ask("4. USB devices (the board is 1a86 7523)",
            Q("for d in /sys/bus/usb/devices/*/idVendor; do p=${d%/*}; echo $(cat $d) $(cat $p/idProduct) $(cat $p/product 2>/dev/null); done"));
        ask("5. Serial drivers in use", Q("grep -i usb /proc/tty/drivers"));
        ask("6. Drivers for this board (ch341) that it has",
            Q("(find /lib/modules -name 'ch34*'; ls -d /sys/bus/usb/drivers/ch34*; zcat /proc/config.gz | grep -E 'CH341|USB_SERIAL=')"));
        ask("7. May the emulator use the port?", Q("id"));
    }
    if (file) { Close(file); file = 0; say("\nSaved as PortCheck.txt.\n"); }
end:
    say("Press Return to close.\n");
    Read(win, &key, 1);
    Close(win);
    return 0;
}
