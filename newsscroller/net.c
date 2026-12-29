/* Gets the news from the BBC over https. Runs in the reader process: bsdsocket.library is opened there, for each visit. */
#include <exec/types.h>
#include <dos/dos.h>
#include <hardware/custom.h>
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
#include "web.h"
#include "roots.h"
#include "feed.h"
#define HOST "feeds.bbci.co.uk"
#define PAGE "/news/rss.xml"
#define PATIENCE 30                            /* seconds without a letter */

struct Library *SocketBase;
static struct web web;
static char answer[120000];
static volatile int *stop;
static struct { struct DateStamp now; ULONG turn, free, beam[16]; } noise;   /* not a real secret, but this news is not one either */

static void shake(void)
{
    ULONG *b = &noise.beam[noise.turn++ & 15];
    *b = (*b << 7 | *b >> 25) ^ *(volatile ULONG *)0xdff004;                  /* where the beam is just now */
}

static int ready(LONG s, int writing)
{
    struct timeval t; fd_set set;
    t.tv_sec = PATIENCE; t.tv_usec = 0;
    FD_ZERO(&set); FD_SET(s, &set);
    return !*stop && WaitSelect(s + 1, writing ? NULL : &set, writing ? &set : NULL, NULL, &t, NULL) > 0 && !*stop;
}
static int in(void *s, unsigned char *b, size_t len)
{
    LONG n = ready(*(LONG *)s, 0) ? recv(*(LONG *)s, b, len, 0) : -1;
    shake(); return n > 0 ? n : -1;
}
static int out(void *s, const unsigned char *b, size_t len)
{
    LONG n = ready(*(LONG *)s, 1) ? send(*(LONG *)s, (void *)b, len, 0) : -1;
    shake(); return n > 0 ? n : -1;
}

static const char *meaning(int e)
{
    if (e == BR_ERR_X509_EXPIRED) return "check the date of the Amiga";
    if (e == BR_ERR_X509_NOT_TRUSTED) return "the BBC has a certificate from a company this version does not know";
    if (e > BR_ERR_X509_OK && e <= BR_ERR_X509_NOT_TRUSTED) return "the certificate of the BBC is not good";
    if (e == BR_ERR_IO) return "the BBC stopped answering";
    return "the BBC and this program do not understand each other";
}

const char *getnews(struct news *to, volatile int *quit)
{
    static int started;
    const char *wrong = NULL;
    struct hostent *h; struct sockaddr_in a; LONG s, len; int e;
    stop = quit;
    if (!(SocketBase = OpenLibrary("bsdsocket.library", 0))) return "the Amiga is not online";
    if (!started) { websetup(&web, TAs, TAs_NUM); started = 1; }
    shake();
    if (!(h = gethostbyname(HOST))) wrong = "the BBC can not be found";
    else {
        memset(&a, 0, sizeof a);
        a.sin_len = sizeof a; a.sin_family = AF_INET; a.sin_port = 443;
        memcpy(&a.sin_addr, h->h_addr, 4);
        s = socket(AF_INET, SOCK_STREAM, 0);
        if (s < 0 || connect(s, (struct sockaddr *)&a, sizeof a) < 0) wrong = "the BBC does not answer";
        else {
            shake(); DateStamp(&noise.now); noise.free = AvailMem(MEMF_ANY);
            len = webget(&web, HOST, PAGE, 722450 + noise.now.ds_Days, noise.now.ds_Minute * 60 + noise.now.ds_Tick / 50,
                &noise, sizeof noise, in, out, &s, answer, sizeof answer, &e);
            if (len >= 0) wrong = takeapart(to, answer, len);
            else {
                wrong = meaning(e);
                if (e > BR_ERR_RECV_FATAL_ALERT && !web.both) { web.both = 1; started = 0; }      /* next time with the other kind too */
            }
        }
        if (s >= 0) CloseSocket(s);
    }
    CloseLibrary(SocketBase); SocketBase = NULL;
    return wrong;
}
