/* Telnet: a small telnet for a Shell window.   Telnet host [port]     Ctrl-] hangs up.
   AmiTCP's own telnet never comes back when the other end hangs up. */
#include <exec/types.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
typedef ULONG Tag;
#include <sys/types.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <proto/bsdsocket.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

enum { SE = 240, SB = 250, WILL, WONT, DO, DONT, IAC };
struct Library *SocketBase;
static UBYTE in[1024], out[1024];
static ULONG answered[4][8];
static LONG s = -1;

static void answer(int cmd, int opt)            /* each request once, so two ends cannot loop */
{
    int r = cmd == WILL ? (opt == 1 || opt == 3 ? DO : DONT) : cmd == DO ? (opt == 3 ? WILL : WONT) : 0;
    UBYTE m[3];
    if (!r || (answered[r - WILL][opt >> 5] >> (opt & 31) & 1)) return;
    answered[r - WILL][opt >> 5] |= 1UL << (opt & 31);
    m[0] = IAC; m[1] = r; m[2] = opt;
    send(s, m, 3, 0);
}

int main(int argc, char **argv)
{
    struct sockaddr_in a;
    struct hostent *h;
    BPTR con = Input(), scr = Output();
    LONG n, i, o;
    int state = 0, cmd = 0, rc = 0;
    if (argc < 2) { printf("Telnet host [port]\n"); return 5; }
    if (!(SocketBase = OpenLibrary("bsdsocket.library", 0))) { printf("Not online. Open Go online first.\n"); return 20; }
    memset(&a, 0, sizeof(a));
    a.sin_len = sizeof(a); a.sin_family = AF_INET; a.sin_port = argc > 2 ? atoi(argv[2]) : 23;
    if (!(h = gethostbyname(argv[1]))) { printf("Cannot find %s\n", argv[1]); rc = 10; goto end; }
    memcpy(&a.sin_addr, h->h_addr, 4);
    s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0 || connect(s, (struct sockaddr *)&a, sizeof(a)) < 0) { printf("%s does not answer\n", argv[1]); rc = 10; goto end; }
    printf("Connected to %s. Ctrl-] hangs up.\n", argv[1]); fflush(stdout);
    SetMode(con, 1);                            /* every key at once, and none shown here */
    for (;;) {
        fd_set r;
        struct timeval t;
        while (WaitForChar(con, 0)) {
            if ((n = Read(con, in, 64)) <= 0) goto closed;
            for (i = 0; i < n; i++) if (in[i] == 29) goto closed;
            for (i = o = 0; i < n; i++) {
                if (in[i] == 0x9B) { out[o++] = 27; out[o++] = '['; }      /* cursor keys */
                else { out[o++] = in[i]; if (in[i] == 13) out[o++] = 0; else if (in[i] == IAC) out[o++] = IAC; }
            }
            if (send(s, out, o, 0) < 0) goto closed;
        }
        if (SetSignal(0, SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C) { out[0] = 3; send(s, out, 1, 0); }
        FD_ZERO(&r); FD_SET(s, &r);
        t.tv_secs = 0; t.tv_micro = 40000;
        n = WaitSelect(s + 1, &r, NULL, NULL, &t, NULL);
        if (n <= 0) continue;
        if ((n = recv(s, in, sizeof(in), 0)) <= 0) break;
        for (i = o = 0; i < n; i++) {
            UBYTE c = in[i];
            switch (state) {
            case 0: if (c == IAC) state = 1; else if (c) out[o++] = c; break;
            case 1:
                if (c == IAC) { out[o++] = c; state = 0; }
                else if (c >= WILL && c <= DONT) { cmd = c; state = 2; }
                else state = c == SB ? 3 : 0;
                break;
            case 2: answer(cmd, c); state = 0; break;
            case 3: if (c == IAC) state = 4; break;
            case 4: state = c == SE ? 0 : 3; break;
            }
        }
        if (o) Write(scr, out, o);
    }
closed:
    SetMode(con, 0);
    printf("\n\033[0mHung up.\n");
end:
    if (s >= 0) CloseSocket(s);
    CloseLibrary(SocketBase);
    return rc;
}
