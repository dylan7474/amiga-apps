/* PicoUpdate FILE [ADDRESS PORT]: puts a new program into the Pico, over its USB cable.
   The whole file is read first: it may be on the Phobos drive, which itself goes through the Pico. */
#include <exec/types.h>
#include <exec/memory.h>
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
#include <stdlib.h>
#include <stdio.h>

#define PIECE 3072
struct Library *SocketBase;
static struct sockaddr_in to;
static char answer[600];

static int ready(int s, int out, int secs)
{
    fd_set r; struct timeval w;
    FD_ZERO(&r); FD_SET(s, &r); w.tv_secs = secs; w.tv_micro = 0;
    return WaitSelect(s + 1, out ? NULL : &r, out ? &r : NULL, NULL, &w, NULL) > 0;
}

/* One question to the Pico. Gives its answer (after the heading), or NULL when there was none. */
static char *ask(const char *path, const UBYTE *d, LONG n, int secs)
{
    static UBYTE m[PIECE + 300];
    LONG len, at, one = 1, g; char *e = NULL, x[32]; int s;
    sprintf((char *)m, "%s %s HTTP/1.0\r\nX-Update: 1\r\nContent-Length: %ld\r\n\r\n", d ? "POST" : "GET", path, (long)n);
    len = strlen((char *)m); if (n) memcpy(m + len, d, n);
    len += n;
    if ((s = socket(AF_INET, SOCK_STREAM, 0)) < 0) return NULL;
    IoctlSocket(s, FIONBIO, (char *)&one);
    connect(s, (struct sockaddr *)&to, sizeof(to));
    g = sizeof(x);
    if (ready(s, 1, secs) && getpeername(s, (struct sockaddr *)x, &g) == 0) {
        for (at = 0; at < len; at += g) {
            if (!ready(s, 1, secs)) break;
            if ((g = send(s, m + at, len - at, 0)) <= 0) break;
        }
        if (at >= len) {
            for (at = 0; at < (LONG)sizeof(answer) - 1; at += g) {
                if (!ready(s, 0, secs)) break;
                if ((g = recv(s, answer + at, sizeof(answer) - 1 - at, 0)) <= 0) break;
            }
            answer[at] = 0;
            if ((e = strstr(answer, "\r\n\r\n"))) {
                e += 4;
                if (strncmp(answer, "HTTP/1.0 200", 12) || !strchr(e, '\n')) e = NULL;      /* cut off, or an older program */
                else *strchr(e, '\n') = 0;
            }
        }
    }
    CloseSocket(s);
    return e;
}
static char *askOften(const char *path, const UBYTE *d, LONG n, int secs)
{
    int i; char *a;
    for (i = 0; i < 6; i++) {
        if ((a = ask(path, d, n, secs))) return a;
        if (SetSignal(0, 0) & SIGBREAKF_CTRL_C) return NULL;
        Delay(50);
    }
    return NULL;
}

static int work(const UBYTE *f, LONG size)
{
    char *a, path[40], old[100]; LONG at, n; int i;
    if (!(a = askOften("/update/version", NULL, 0, 5))) { printf("The Pico does not answer, or its program is too old for this.\n"); return 10; }
    strncpy(old, a, 99); old[99] = 0;
    printf("In the Pico now: version %s\n", old + 3);
    if (!(a = askOften("/update/begin", f, 16, 20)) || strncmp(a, "OK", 2)) { printf("The Pico says: %s\n", a ? a : "nothing"); return 10; }
    for (at = 16; at < size; at += n) {
        n = size - at < PIECE ? size - at : PIECE;
        sprintf(path, "/update/data/%ld", (long)(at - 16));
        if (!(a = askOften(path, f + at, n, 15)) || strncmp(a, "OK", 2)) {
            printf("\nThe Pico says: %s\nNothing was changed. Try again.\n", a ? a : "nothing"); return 10;
        }
        printf("\rSent: %ld%%", (long)((at + n) * 100 / size)); fflush(stdout);
        if (SetSignal(0, SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C) { printf("\nStopped. Nothing was changed.\n"); return 5; }
    }
    printf("\nThe Pico checks it...\n");
    for (i = 0; i < 4 && !(a = ask("/update/end", (const UBYTE *)"", 0, 30)); i++) {
        Delay(400);         /* the answer got lost: perhaps it is restarting already */
        if ((a = askOften("/update/version", NULL, 0, 5)) && strcmp(a, old)) { printf("In the Pico now: version %s\nDone.\n", a + 3); return 0; }
    }
    if (!a || strncmp(a, "OK", 2)) { printf("The Pico says: %s\nTry again.\n", a ? a : "nothing"); return 10; }
    printf("All well. The Pico restarts now: leave it plugged in.\n");
    Delay(400);
    for (i = 0; i < 6; i++) {
        if ((a = ask("/update/version", NULL, 0, 5))) {
            printf("In the Pico now: version %s\n", a + 3);
            if (strcmp(a, old)) { printf("Done.\n"); return 0; }
            printf("That is the same version as before.\n"); return 5;
        }
        if (SetSignal(0, 0) & SIGBREAKF_CTRL_C) break;
        Delay(100);
    }
    /* THEA1200 keeps the lost USB connection until its power goes off */
    printf("The Pico has the new version, but this Amiga has lost the line to it.\n"
           "Switch the Amiga off and on again. Leave the Pico plugged in.\n");
    return 5;
}

int main(int c, char **v)
{
    static const UBYTE pico[4] = { 10, 77, 0, 1 };
    BPTR h; UBYTE *f = NULL; LONG size = 0, at = 0, g; int rc = 10;
    if (c != 2 && c != 4) { printf("PicoUpdate FILE\n"); return 10; }
    if ((h = Open(v[1], MODE_OLDFILE))) {
        Seek(h, 0, OFFSET_END); size = Seek(h, 0, OFFSET_BEGINNING);
        if (size > 16 && size < 1000000 && (f = AllocMem(size, MEMF_ANY)))
            while (at < size && (g = Read(h, f + at, size - at)) > 0) at += g;
        Close(h);
    }
    if (!f || at < size || memcmp(f, "ZZPICO1\n", 8)) printf("I cannot read %s, or it is not a program for the Pico.\n", v[1]);
    else if (!(SocketBase = OpenLibrary("bsdsocket.library", 0))) printf("Double-click Go online first.\n");
    else {
        memset(&to, 0, sizeof(to)); to.sin_len = sizeof(to); to.sin_family = AF_INET; memcpy(&to.sin_addr, pico, 4); to.sin_port = 80;
        if (c == 4) { to.sin_addr.s_addr = inet_addr(v[2]); to.sin_port = atoi(v[3]); }
        rc = work(f, size);
        CloseLibrary(SocketBase);
    }
    if (f) FreeMem(f, size);
    return rc;
}
