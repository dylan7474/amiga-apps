/* Runs on Linux and, with amiga-run, as a 68020 program: a whole https talk with a server in this same program,
   the certificates of the BBC, and the news from a saved answer. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../web.h"
#include "../roots.h"
#include "../feed.h"
#include "bbcchain.h"
#include "sampleroot.h"
#include "chain-rsa.h"
#include "key-rsa.h"
#define DAYS (719528 + 20816)                  /* 29 December 2026 */
static struct web w;
static br_ssl_server_context srv; static unsigned char srvbuf[BR_SSL_BUFSIZE_BIDI];
static char page[100000], got[100000]; static long pagelen, sent; static int asked, bad;

static void serve(void)                        /* the server does all it can */
{
    br_ssl_engine_context *e = &srv.eng; size_t n; unsigned char *p; unsigned s;
    while ((s = br_ssl_engine_current_state(e)) & (BR_SSL_RECVAPP | BR_SSL_SENDAPP)) {
        if (s & BR_SSL_RECVAPP) { p = br_ssl_engine_recvapp_buf(e, &n); if (n >= 4 && !memcmp(p + n - 4, "\r\n\r\n", 4)) asked = 1; br_ssl_engine_recvapp_ack(e, n); continue; }
        if (!asked) break;
        if (sent == pagelen) { br_ssl_engine_close(e); break; }
        p = br_ssl_engine_sendapp_buf(e, &n); if ((long)n > pagelen - sent) n = pagelen - sent;
        memcpy(p, page + sent, n); sent += n; br_ssl_engine_sendapp_ack(e, n); br_ssl_engine_flush(e, 0);
    }
}
static int in(void *c, unsigned char *b, size_t len)
{
    size_t n; unsigned char *p;
    serve();
    if (!(br_ssl_engine_current_state(&srv.eng) & BR_SSL_SENDREC)) return -1;
    p = br_ssl_engine_sendrec_buf(&srv.eng, &n); if (n > len) n = len;
    memcpy(b, p, n); br_ssl_engine_sendrec_ack(&srv.eng, n); return n;
}
static int out(void *c, const unsigned char *b, size_t len)
{
    size_t n; unsigned char *p;
    serve();
    if (!(br_ssl_engine_current_state(&srv.eng) & BR_SSL_RECVREC)) return -1;
    p = br_ssl_engine_recvrec_buf(&srv.eng, &n); if (n > len) n = len;
    memcpy(p, b, n); br_ssl_engine_recvrec_ack(&srv.eng, n); return n;
}
static long talk(const char *host, int days, int *err)
{
    asked = 0; sent = 0;
    br_ssl_server_reset(&srv);
    return webget(&w, host, "/news/rss.xml", days, 0, "noise for the test", 18, in, out, NULL, got, sizeof got, err);
}
static void check(const char *t, int good) { printf("%s %s\n", good ? "good " : "WRONG", t); fflush(stdout); if (!good) bad++; }

static int chain(const char *host, int days, int spoil)
{
    const br_x509_class **v = &w.xc.vtable; int i;
    br_x509_minimal_set_time(&w.xc, days, 0);
    (*v)->start_chain(v, host);
    for (i = 0; i < BBC_LEN; i++) {
        (*v)->start_cert(v, BBC[i].data_len);
        if (i || !spoil) (*v)->append(v, BBC[i].data, BBC[i].data_len);
        else { unsigned char *c = malloc(BBC[0].data_len); memcpy(c, BBC[0].data, BBC[0].data_len); c[BBC[0].data_len - 20] ^= 1; (*v)->append(v, c, BBC[0].data_len); free(c); }
        (*v)->end_cert(v);
    }
    return (*v)->end_chain(v);
}

int main(int argc, char **argv)
{
    static br_ssl_session_cache_lru lru; static unsigned char store[2000]; static struct news news;
    int err, i, fine = 1; FILE *f = fopen(argc > 1 ? argv[1] : "test/answer.txt", "rb"); const char *wrong;
    if (!f) return 20;
    pagelen = fread(page, 1, sizeof page, f); fclose(f);
    websetup(&w, TAs, TAs_NUM);
    check("the BBC's certificates", chain("feeds.bbci.co.uk", DAYS, 0) == 0);
    check("not for another name", chain("example.com", DAYS, 0) == BR_ERR_X509_BAD_SERVER_NAME);
    check("not in 1990", chain("feeds.bbci.co.uk", DAYS - 13000, 0) == BR_ERR_X509_EXPIRED);
    check("not after a change", chain("feeds.bbci.co.uk", DAYS, 1) == BR_ERR_X509_BAD_SIGNATURE);
    websetup(&w, SAs, SAs_NUM);
    br_ssl_server_init_full_rsa(&srv, CHAIN, CHAIN_LEN, &RSA);
    br_ssl_engine_set_buffer(&srv.eng, srvbuf, sizeof srvbuf, 1);
    br_ssl_engine_inject_entropy(&srv.eng, "server", 6);
    br_ssl_session_cache_lru_init(&lru, store, sizeof store); br_ssl_server_set_cache(&srv, &lru.vtable);
    check("a whole page over https", talk("localhost", DAYS, &err) == pagelen && !memcmp(page, got, pagelen));
    memset(got, 0, sizeof got);
    check("again, the short greeting", talk("localhost", DAYS, &err) == pagelen && !memcmp(page, got, pagelen));
    w.again = 0;                               /* only a full greeting looks at the certificates; NewsScroller has one address */
    check("a wrong name is refused", talk("example.com", DAYS, &err) == -1 && err == BR_ERR_X509_BAD_SERVER_NAME);
    wrong = takeapart(&news, page, pagelen);
    check("the news", !wrong && news.n > 5);
    if (wrong) puts(wrong);
    if ((f = fopen("test/answer.lines", "rb"))) {
        static char want[300];
        for (i = 0; i < news.n && fine; i++) { fine = fgets(want, 300, f) != NULL; want[strcspn(want, "\n")] = 0; if (strcmp(want, news.line[i])) { fine = 0; printf("%s\n%s\n", want, news.line[i]); } }
        check("every line as it should be", fine && !fgets(want, 300, f)); fclose(f);
    }
    if (argc > 2) {                            /* spoiled answers: may give no news, may not read or write outside */
        for (i = 0; i < 20000; i++) {
            long len = i % 4 ? pagelen : rand() % pagelen; int k = rand() % 30; char *c = malloc(len + 1);
            memcpy(c, page, len);
            while (k-- && len) { long at = rand() % (k % 2 && len > 900 ? 900 : len); c[at] = k % 3 ? "<>&;#]x\r\n\xe2\xff"[rand() % 11] : rand(); }
            takeapart(&news, c, len); free(c);
        }
        puts("good  20000 spoiled answers"); takeapart(&news, page, pagelen);
    }
    printf("%s, %d headlines\n", news.when, news.n);
    puts(bad ? "WRONG" : "web: all good");
    return bad ? 20 : 0;
}
