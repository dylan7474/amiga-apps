/* NetTime: sets the Amiga's clock from the internet (SNTP), in UK time with summer time.  NetTime [server] */
#include <exec/types.h>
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

struct Library *SocketBase;
LONG SystemTagList(const char *, const ULONG *);

static int leap(int y) { return y % 4 == 0; }                   /* right until 2099 */
static int mdays(int m, int y) { static const char d[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 }; return d[m] + (m == 1 && leap(y)); }
/* t is seconds since the start of 2000, which was a Saturday */
static void split(ULONG t, int *y, int *m, int *d)
{
    ULONG n = t / 86400;
    for (*y = 2000; n >= 365 + leap(*y); (*y)++) n -= 365 + leap(*y);
    for (*m = 0; n >= mdays(*m, *y); (*m)++) n -= mdays(*m, *y);
    *d = n + 1;
}
static int summer(ULONG t)      /* from the last Sunday of March to the last one of October, 1:00 UTC */
{
    int y, m, d, wd = (t / 86400 + 6) % 7, last;                /* 0 = Sunday */
    split(t, &y, &m, &d);
    if (m != 2 && m != 9) return m > 2 && m < 9;
    last = 31 - ((wd + 31 - d) % 7);
    return (d > last || (d == last && t % 86400 >= 3600)) == (m == 2);
}

int main(int argc, char **argv)
{
    static const char mon[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char *host = argc > 1 ? argv[1] : "pool.ntp.org";
    struct sockaddr_in a;
    struct hostent *h;
    struct timeval w;
    UBYTE p[48];
    char cmd[60];
    fd_set r;
    ULONG t;
    int s = -1, y, m, d, i, rc = 5;
    if (!(SocketBase = OpenLibrary("bsdsocket.library", 0))) { printf("Not online.\n"); return 10; }
    memset(&a, 0, sizeof(a)); a.sin_len = sizeof(a); a.sin_family = AF_INET; a.sin_port = 123;
    for (i = 0; !(h = gethostbyname(host)) && i < 3; i++) Delay(100);       /* the Wi-Fi may have only just come up */
    if (h && (s = socket(AF_INET, SOCK_DGRAM, 0)) >= 0) {
        memcpy(&a.sin_addr, h->h_addr, 4);
        if (connect(s, (struct sockaddr *)&a, sizeof(a)) == 0)
            for (i = 0; i < 3 && rc; i++) {
                memset(p, 0, sizeof(p)); p[0] = 0x23;
                send(s, p, 48, 0);
                FD_ZERO(&r); FD_SET(s, &r); w.tv_secs = 2; w.tv_micro = 0;
                if (WaitSelect(s + 1, &r, NULL, NULL, &w, NULL) <= 0 || recv(s, p, 48, 0) < 48 || (p[0] & 7) != 4 || !p[1]) continue;
                t = (ULONG)p[40] << 24 | (ULONG)p[41] << 16 | p[42] << 8 | p[43];
                t -= 3155673600UL;                              /* from 1900 to 2000; still right after 2036 */
                if (summer(t)) t += 3600;
                split(t, &y, &m, &d);
                sprintf(cmd, "C:Date %02d-%.3s-%02d %02d:%02d:%02d", d, mon + m * 3, y % 100, (int)(t / 3600 % 24), (int)(t / 60 % 60), (int)(t % 60));
                if (SystemTagList(cmd, NULL) == 0) { printf("Clock set: %s\n", cmd + 7); rc = 0; }
            }
    }
    if (rc) printf("The clock was not set: no answer from %s\n", host);
    if (s >= 0) CloseSocket(s);
    CloseLibrary(SocketBase);
    return rc;
}
