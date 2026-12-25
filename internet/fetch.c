/* Fetch: downloads a web address to a file.   Fetch http://aminet.net/path/file.lha [Ram:name]
   http only: https needs far more than this. Follows redirects. Needs an IP stack (bsdsocket.library). */
#include <exec/types.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
typedef ULONG Tag;
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <proto/bsdsocket.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

struct Library *SocketBase;
static char host[128], path[600], name[128], head[4096], req[900];
static UBYTE buf[8192];

static int split(const char *u)                 /* http://host[:port]/path, returns the port or 0 */
{
    int port = 80, n;
    const char *p, *c;
    if (!strncmp(u, "https:", 6)) { printf("That address needs https, which Fetch cannot do.\n"); return 0; }
    if (!strncmp(u, "http://", 7)) u += 7;
    p = strchr(u, '/');
    n = p ? p - u : (int)strlen(u);
    if (!n || n >= (int)sizeof(host) || (p && strlen(p) >= sizeof(path))) { printf("That address does not look right.\n"); return 0; }
    memcpy(host, u, n); host[n] = 0;
    strcpy(path, p ? p : "/");
    if ((c = strchr(host, ':'))) { port = atoi(c + 1); host[c - host] = 0; }
    return port;
}

static char *field(const char *f)               /* a line of the answer's heading */
{
    char *p = head;
    int n = strlen(f), i;
    while ((p = strstr(p, "\r\n"))) {
        p += 2;
        for (i = 0; i < n && (p[i] | 32) == (f[i] | 32); i++) ;
        if (i == n) { p += n; while (*p == ' ') p++; return p; }
    }
    return NULL;
}

int main(int argc, char **argv)
{
    const char *url = argc > 1 ? argv[1] : NULL, *out = argc > 2 ? argv[2] : NULL;
    static char next[700];
    int hops = 0, rc = 20, port;
    if (!url) { printf("Fetch http://address/file [file name]\n"); return 5; }
    if (!(SocketBase = OpenLibrary("bsdsocket.library", 0))) { printf("Not online. Open Go online first.\n"); return 20; }
again:
    if ((port = split(url))) {
        struct hostent *h = gethostbyname(host);
        LONG s = -1, n, got = 0, total = -1, shown = 0, used = 0;
        char *end = NULL, *p;
        BPTR f = 0;
        struct sockaddr_in a;
        if (!h) { printf("Cannot find %s\n", host); goto done; }
        memset(&a, 0, sizeof(a));
        a.sin_len = sizeof(a); a.sin_family = AF_INET; a.sin_port = port;
        memcpy(&a.sin_addr, h->h_addr, 4);
        s = socket(AF_INET, SOCK_STREAM, 0);
        if (s < 0 || connect(s, (struct sockaddr *)&a, sizeof(a)) < 0) { printf("%s does not answer\n", host); goto close; }
        sprintf(req, "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: Fetch-Amiga/1.0\r\n\r\n", path, host);
        send(s, req, strlen(req), 0);
        while (!end && used < (LONG)sizeof(head) - 1 && (n = recv(s, head + used, sizeof(head) - 1 - used, 0)) > 0) {
            used += n; head[used] = 0; end = strstr(head, "\r\n\r\n");
        }
        if (!end) { printf("No proper answer from %s\n", host); goto close; }
        end[2] = 0;
        n = atoi(head + 9);
        if (n >= 301 && n <= 308 && (p = field("Location:")) && hops++ < 5) {
            int i;
            for (i = 0; p[i] && p[i] != '\r' && i < 690; i++) next[i] = p[i];
            next[i] = 0;
            CloseSocket(s);
            if (next[0] == '/') { memmove(next + strlen(host) + 7, next, strlen(next) + 1); memcpy(next, "http://", 7); memcpy(next + 7, host, strlen(host)); }
            url = next;
            goto again;
        }
        if (n != 200) { printf("%s answered %d\n", host, n); goto close; }
        if ((p = field("Content-Length:"))) total = atol(p);
        if (!out) {
            p = strrchr(path, '/') + 1;
            strncpy(name, *p ? p : "index.html", 30);           /* the longest name the Amiga allows */
            out = name;
        }
        if (!(f = Open(out, MODE_NEWFILE))) { printf("Cannot write %s\n", out); goto close; }
        n = head + used - (end + 4);
        if (n > 0 && Write(f, end + 4, n) != n) goto full;
        got = n;
        while ((n = recv(s, buf, sizeof(buf), 0)) > 0) {
            if (Write(f, buf, n) != n) goto full;
            got += n;
            if (got - shown > 20000) { shown = got; printf("\r%d of %d ", got, total); fflush(stdout); }
            if (SetSignal(0, SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C) { printf("\nStopped.\n"); goto close; }
        }
        if (total >= 0 && got != total) printf("\rNOT COMPLETE: %d of %d bytes\n", got, total);
        else { printf("\r%s: %d bytes\n", out, got); rc = 0; }
        goto close;
full:   printf("\nThe disk is full.\n");
close:  if (f) Close(f);
        if (s >= 0) CloseSocket(s);
    }
done:
    CloseLibrary(SocketBase);
    return rc;
}
