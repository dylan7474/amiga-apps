/* Fetches aircraft.json every 5 seconds, in a process of its own so that the radar
   never stands still.  Needs an internet connection (bsdsocket.library). */
#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dostags.h>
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
#include "net.h"

#define ROOM 200000                     /* bytes for one answer; 100 aircraft need about 50000 */
#define EVERY 5                         /* seconds */

struct Library *SocketBase;
struct Plane fetched[2][MAXPLANES];
volatile int fetched_now, fetched_count, home_known;
volatile unsigned long fetched_turn;
const char *volatile net_problem = "Connecting";
volatile long home_lat, home_lon;

static char host[100], folder[160], request[400], *answer;
static int port;
static struct Process *child;
static volatile BOOL stop, ended;

static BOOL split(const char *a)
{
    const char *p;
    int n;
    if (!strncmp(a, "http://", 7)) a += 7;
    p = strchr(a, '/');
    n = p ? p - a : (int)strlen(a);
    if (!n || n >= (int)sizeof host || (p && strlen(p) >= sizeof folder)) return FALSE;
    memcpy(host, a, n); host[n] = 0;
    strcpy(folder, p ? p : "");
    n = strlen(folder);
    if (n && folder[n - 1] == '/') folder[n - 1] = 0;
    port = 80;
    if ((p = strchr(host, ':'))) {
        const char *d = p + 1;
        for (port = 0; *d >= '0' && *d <= '9' && port < 65536; d++) port = port * 10 + *d - '0';
        host[p - host] = 0;
        if (*d || port < 1 || port > 65535) return FALSE;
    }
    return TRUE;
}

static BOOL readable(LONG s)                    /* wait for data, at most 6 seconds */
{
    struct timeval t;
    fd_set r;
    t.tv_sec = 6; t.tv_usec = 0;
    FD_ZERO(&r); FD_SET(s, &r);
    return WaitSelect(s + 1, &r, NULL, NULL, &t, NULL) > 0;
}

static const char *get(const char *file)        /* the text of a file from the receiver, or NULL */
{
    struct sockaddr_in a;
    struct hostent *h;
    const char *text = NULL;
    LONG s, n, used = 0;

    if (!(h = gethostbyname((STRPTR)host))) { net_problem = "Address unknown"; return NULL; }
    memset(&a, 0, sizeof a);
    a.sin_len = sizeof a; a.sin_family = AF_INET; a.sin_port = port;
    memcpy(&a.sin_addr, h->h_addr, 4);
    if ((s = socket(AF_INET, SOCK_STREAM, 0)) < 0) { net_problem = "Not online"; return NULL; }
    net_problem = "Receiver silent";
    if (connect(s, (struct sockaddr *)&a, sizeof a) >= 0) {
        strcpy(request, "GET "); strcat(request, folder); strcat(request, file);
        strcat(request, " HTTP/1.0\r\nHost: "); strcat(request, host);
        strcat(request, "\r\nUser-Agent: Radar1090-Amiga/1.0\r\n\r\n");
        send(s, request, strlen(request), 0);
        while (!stop && used < ROOM - 1 && readable(s) && (n = recv(s, answer + used, ROOM - 1 - used, 0)) > 0) used += n;
        answer[used] = 0;
        if (used > 12 && !strncmp(answer, "HTTP/1.", 7)) {
            text = strstr(answer, "\r\n\r\n");
            if (strncmp(answer + 9, "200", 3)) { text = NULL; net_problem = "Wrong address"; }
        }
    }
    CloseSocket(s);
    return text ? text + 4 : NULL;
}

static void look(void)
{
    const char *text;
    int n = 0, spare = 1 - fetched_now;
    long lat, lon;
    if (!(SocketBase = OpenLibrary("bsdsocket.library", 0))) net_problem = "Not online";
    else {
        if (!home_known && (text = get("/receiver.json"))) {
            if (parse_place(text, &lat, &lon)) { home_lat = lat; home_lon = lon; home_known = 1; }
            else net_problem = "No position";           /* the receiver does not say where it is */
        }
        if (home_known && !stop && (text = get("/aircraft.json"))) {
            n = parse_planes(text, fetched[spare], MAXPLANES);
            if (n < 0) { n = 0; net_problem = "Bad answer"; } else net_problem = NULL;
        }
        CloseLibrary(SocketBase); SocketBase = NULL;
    }
    Forbid();
    fetched_now = spare; fetched_count = n; fetched_turn++;
    Permit();
}

static void fetcher(void)
{
    int i;
    while (!stop) {
        look();
        for (i = 0; i < EVERY * 5 && !stop; i++) Delay(10);
    }
    Forbid();                                   /* until this process is really gone */
    ended = TRUE;
}

int net_start(const char *address)
{
    if (!split(address)) { net_problem = "Wrong address"; return 0; }
    if (!(answer = AllocVec(ROOM, MEMF_ANY))) { net_problem = "Out of memory"; return 0; }
    child = CreateNewProcTags(NP_Entry, (ULONG)fetcher, NP_Name, (ULONG)"Radar1090 network", NP_StackSize, 16384, TAG_DONE);
    if (!child) net_problem = "Out of memory";
    return child != NULL;
}

void net_stop(void)
{
    if (child) {
        stop = TRUE;
        for (;;) {                              /* Ctrl-C ends a network call that is waiting */
            Forbid();
            if (ended) { Permit(); break; }
            Signal((struct Task *)child, SIGBREAKF_CTRL_C);
            Permit();
            Delay(5);
        }
        child = NULL;
    }
    FreeVec(answer); answer = NULL;
}
