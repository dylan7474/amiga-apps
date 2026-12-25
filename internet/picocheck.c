/* PicoCheck: is the Pico there, and has it Wi-Fi?  Always comes back: AmiTCP's ping can wait for ever when nothing answers.
   Gives 0 = both, 5 = the Pico without Wi-Fi, 10 = no Pico. */
#include <exec/types.h>
#include <proto/exec.h>
#include <proto/dos.h>
typedef ULONG Tag;
#include <sys/types.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <netinet/in.h>
#include <proto/bsdsocket.h>
#include <string.h>
#include <stdio.h>

struct Library *SocketBase;

int main(void)
{
    static const UBYTE pico[4] = { 10, 77, 0, 1 };
    /* asks the name server for aminet.net: any answer with an address in it will do */
    static const UBYTE ask[] = { 0x4a, 0x31, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 6, 'a', 'm', 'i', 'n', 'e', 't', 3, 'n', 'e', 't', 0, 0, 1, 0, 1 };
    struct sockaddr_in a;
    struct timeval w;
    UBYTE b[512];
    fd_set r;
    LONG one = 1;
    int s, i, there = 0, rc = 10;
    if (!(SocketBase = OpenLibrary("bsdsocket.library", 0))) return 10;
    memset(&a, 0, sizeof(a)); a.sin_len = sizeof(a); a.sin_family = AF_INET; memcpy(&a.sin_addr, pico, 4);
    /* its settings page answers with or without Wi-Fi */
    for (i = 0; i < 3 && !there; i++) {
        if ((s = socket(AF_INET, SOCK_STREAM, 0)) < 0) break;
        IoctlSocket(s, FIONBIO, (char *)&one);
        a.sin_port = 80;
        connect(s, (struct sockaddr *)&a, sizeof(a));
        FD_ZERO(&r); FD_SET(s, &r); w.tv_secs = i ? 5 : 3; w.tv_micro = 0;
        if (WaitSelect(s + 1, NULL, &r, NULL, &w, NULL) > 0) {
            LONG n = sizeof(b);
            there = getpeername(s, (struct sockaddr *)b, &n) == 0;      /* connected, not refused */
            if (!there) Delay(100);
        }
        CloseSocket(s);
        if (!i && !there) { printf("Waiting for the Pico...\n"); fflush(stdout); }
    }
    if (there && (s = socket(AF_INET, SOCK_DGRAM, 0)) >= 0) {
        rc = 5; a.sin_port = 53;
        if (connect(s, (struct sockaddr *)&a, sizeof(a)) == 0)
            for (i = 0; i < 12 && rc; i++) {
                if (i == 2) { printf("Waiting for the Wi-Fi...\n"); fflush(stdout); }
                send(s, (void *)ask, sizeof(ask), 0);
                FD_ZERO(&r); FD_SET(s, &r); w.tv_secs = 2; w.tv_micro = 0;
                if (WaitSelect(s + 1, &r, NULL, NULL, &w, NULL) > 0) {
                    if (recv(s, b, sizeof(b), 0) > (LONG)sizeof(ask) && b[0] == ask[0] && b[1] == ask[1] && b[7]) rc = 0;
                    else Delay(50);
                }
            }
        CloseSocket(s);
    }
    CloseLibrary(SocketBase);
    return rc;
}
