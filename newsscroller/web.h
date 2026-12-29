/* https for one page, with BearSSL. No Amiga calls in here: the caller gives the way to read and write the line. */
#include "bearssl.h"
struct web {
    br_ssl_client_context sc; br_x509_minimal_context xc; br_sslio_context io;
    unsigned char buf[BR_SSL_BUFSIZE_MONO];
    int both, again;                /* both: the certificates that take more work too; again: the server knows us, so the short greeting will do */
};
typedef int (*lineio)(void *, unsigned char *, size_t);
typedef int (*lineout)(void *, const unsigned char *, size_t);

static void websetup(struct web *w, const br_x509_trust_anchor *ta, int n)
{
    static const uint16_t suites[] = { BR_TLS_ECDHE_RSA_WITH_CHACHA20_POLY1305_SHA256, BR_TLS_ECDHE_ECDSA_WITH_CHACHA20_POLY1305_SHA256 };
    br_ssl_engine_context *e = &w->sc.eng;
    int i;
    static const br_hash_class *const hashes[] = { &br_sha256_vtable, &br_sha384_vtable, &br_sha512_vtable };
    br_ssl_client_zero(&w->sc);
    br_ssl_engine_set_versions(e, BR_TLS12, BR_TLS12);
    br_x509_minimal_init(&w->xc, &br_sha256_vtable, ta, n);
    br_ssl_engine_set_suites(e, suites, w->both ? 2 : 1);
    br_ssl_engine_set_ec(e, &br_ec_all_m31);
    br_ssl_client_set_rsapub(&w->sc, &br_rsa_i31_public);
    br_ssl_engine_set_rsavrfy(e, &br_rsa_i31_pkcs1_vrfy);
    br_ssl_engine_set_ecdsa(e, &br_ecdsa_i31_vrfy_asn1);
    br_x509_minimal_set_rsa(&w->xc, &br_rsa_i31_pkcs1_vrfy);
    br_x509_minimal_set_ecdsa(&w->xc, &br_ec_all_m31, &br_ecdsa_i31_vrfy_asn1);
    for (i = 0; i < 3; i++) {
        int id = br_sha256_ID + i;
        br_ssl_engine_set_hash(e, id, hashes[i]);
        br_x509_minimal_set_hash(&w->xc, id, hashes[i]);
    }
    br_ssl_engine_set_prf_sha256(e, &br_tls12_sha256_prf);
    br_ssl_engine_set_chapol(e, &br_sslrec_in_chapol_vtable, &br_sslrec_out_chapol_vtable);
    br_ssl_engine_set_chacha20(e, &br_chacha20_ct_run);
    br_ssl_engine_set_poly1305(e, &br_poly1305_ctmul_run);
    br_ssl_engine_set_x509(e, &w->xc.vtable);
    br_ssl_engine_set_buffer(e, w->buf, sizeof w->buf, 0);
}

/* The answer with its heading goes to out, never more than size - 1 letters. Returns its length, or -1 and *error (BearSSL's number). */
static long webget(struct web *w, const char *host, const char *path, uint32_t days, uint32_t seconds,
    const void *noise, int noiselen, lineio in, lineout outp, void *line, char *out, long size, int *error)
{
    br_ssl_engine_context *e = &w->sc.eng;
    long len = 0; int n;
    const char *part[] = { "GET ", path, " HTTP/1.0\r\nHost: ", host, "\r\nUser-Agent: NewsScroller/0.3 (Amiga)\r\nConnection: close\r\n\r\n" };
    br_x509_minimal_set_time(&w->xc, days, seconds);
    br_ssl_engine_inject_entropy(e, noise, noiselen);
    *error = 0;
    if (!br_ssl_client_reset(&w->sc, host, w->again)) { *error = br_ssl_engine_last_error(e); return -1; }
    br_sslio_init(&w->io, e, in, line, outp, line);
    for (n = 0; n < 5; n++) if (br_sslio_write_all(&w->io, part[n], strlen(part[n])) < 0) break;
    if (n == 5 && br_sslio_flush(&w->io) >= 0)
        while (len < size - 1 && (n = br_sslio_read(&w->io, out + len, size - 1 - len)) > 0) len += n;
    out[len] = 0;
    *error = br_ssl_engine_last_error(e);
    if (*error == BR_ERR_IO && len) *error = 0;         /* the server just hung up: the caller looks at Content-Length */
    if (*error) { w->again = 0; return -1; }
    w->again = 1;
    return len;
}
