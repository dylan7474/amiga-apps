/* Linux: the same web.h and feed.h with the real BBC. live 1 = with both kinds of certificate */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <netdb.h>
#include <sys/random.h>
#include <sys/socket.h>
#include "../web.h"
#include "../roots.h"
#include "../feed.h"
static struct web w; static char page[120000]; static struct news n;
static int in(void *s, unsigned char *b, size_t l) { int k = read(*(int *)s, b, l); return k > 0 ? k : -1; }
static int out(void *s, const unsigned char *b, size_t l) { int k = write(*(int *)s, b, l); return k > 0 ? k : -1; }
int main(int argc, char **argv)
{
    struct addrinfo hint = { .ai_family = AF_INET, .ai_socktype = SOCK_STREAM }, *a; int i, s, e; char r[32];
    w.both = argc > 1; websetup(&w, TAs, TAs_NUM);
    if (getaddrinfo("feeds.bbci.co.uk", "443", &hint, &a)) return 20;
    for (i = 0; i < 2; i++) {
        time_t t = time(NULL); long len; const char *bad;
        s = socket(AF_INET, SOCK_STREAM, 0); if (connect(s, a->ai_addr, a->ai_addrlen) || getrandom(r, 32, 0) != 32) return 20;
        len = webget(&w, "feeds.bbci.co.uk", "/news/rss.xml", 719528 + t / 86400, t % 86400, r, 32, in, out, &s, page, sizeof page, &e); close(s);
        bad = len < 0 ? "https failed" : takeapart(&n, page, len);
        printf("live: %ld letters, error %d, suite %04x, %s, %d headlines, %s\n", len, e, w.sc.eng.session.cipher_suite, bad ? bad : "good", n.n, n.when);
        if (bad) return 20;
    }
    freeaddrinfo(a);
    return 0;
}
