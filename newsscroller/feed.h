/* The answer of the BBC (http heading + RSS) becomes lines of Latin-1. No Amiga calls in here: test/ tries it on Linux too. */
#include "net.h"
#define OLDEST (3 * 1440L)                             /* minutes */

static const char plain[] = "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlLlLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";   /* U+0100 .. U+017F without their accents */

static const char *find(const char *p, const char *end, const char *what)
{
    int n = strlen(what);
    for (; p + n <= end; p++) if (*p == *what && !memcmp(p, what, n)) return p;
    return NULL;
}

static long number(const char **p, const char *end)
{
    long n = 0; int i;
    while (*p < end && **p == ' ') ++*p;
    for (i = 0; *p < end && **p >= '0' && **p <= '9' && i < 8; i++) n = n * 10 + *(*p)++ - '0';
    return i ? n : -1;
}

static long daynumber(long y, int m, long d)           /* days since 1970; m = 1..12 */
{
    if (m < 3) { y--; m += 12; }
    return 365 * y + y / 4 - y / 100 + y / 400 + (153 * (m - 3) + 2) / 5 + d - 719469;
}

static long minutes(const char *p, const char *end)    /* "Tue, 29 Dec 2026 20:40:58 GMT": minutes since 1970, -1 = not a time */
{
    static const char months[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    long d, y, h, mi; int m;
    if (!(p = find(p, end, ", "))) return -1;
    p += 2; d = number(&p, end);
    if (end - p < 4) return -1;
    p++;
    for (m = 0; m < 12 && memcmp(p, months + m * 3, 3); m++) ;
    p += 3; y = number(&p, end); h = number(&p, end);
    if (m == 12 || d < 1 || d > 31 || y < 1970 || y > 2100 || h < 0 || h > 23 || p >= end || *p++ != ':') return -1;
    mi = number(&p, end);
    if (mi < 0 || mi > 59) return -1;
    return (daynumber(y, m + 1, d) * 24 + h) * 60 + mi;
}

static void clocktext(char *to, long t, long year)     /* "Tue 20:45", in British time */
{
    static const char days[] = "ThuFriSatSunMonTueWed";
    long a = daynumber(year, 3, 31), b = daynumber(year, 10, 31), d;
    a -= (a + 4) % 7; b -= (b + 4) % 7;                /* the last Sundays; day 0 was a Thursday */
    if (t >= a * 1440 + 60 && t < b * 1440 + 60) t += 60;
    d = t / 1440; t %= 1440;
    memcpy(to, days + d % 7 * 3, 3); to[3] = ' ';
    to[4] = '0' + t / 600; to[5] = '0' + t / 60 % 10; to[6] = ':'; to[7] = '0' + t % 60 / 10; to[8] = '0' + t % 10; to[9] = 0;
}

static unsigned long letter(const char **pp, const char *end, int code)     /* one letter of UTF-8, or &name; */
{
    const unsigned char *p = (const unsigned char *)*pp, *e = (const unsigned char *)end;
    unsigned long c = *p++; int more = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
    if (c == '&' && code) {
        static const struct { const char *name; char c; } names[] = { {"amp;",'&'}, {"lt;",'<'}, {"gt;",'>'}, {"quot;",'"'}, {"apos;",'\''} };
        int i, n;
        for (i = 0; i < 5; i++) { n = strlen(names[i].name); if (e - p >= n && !memcmp(p, names[i].name, n)) { *pp = (const char *)p + n; return names[i].c; } }
        if (p < e && *p == '#') {
            const unsigned char *q = p + 1; int base = 10, k = 0; unsigned long v = 0;
            if (q < e && (*q | 32) == 'x') { base = 16; q++; }
            for (; q < e && k < 7; q++, k++) {
                int g = *q >= '0' && *q <= '9' ? *q - '0' : base == 16 && (*q | 32) >= 'a' && (*q | 32) <= 'f' ? (*q | 32) - 'a' + 10 : -1;
                if (g < 0) break;
                v = v * base + g;
            }
            if (k && q < e && *q == ';') { *pp = (const char *)q + 1; return v; }
        }
    }
    if (c >= 0x80) c = more ? c & (0x3f >> more) : '?';
    while (more-- && p < e && (*p & 0xc0) == 0x80) c = c << 6 | (*p++ & 0x3f);
    *pp = (const char *)p;
    return c;
}

static void latin(char *to, const char *p, const char *end)       /* at most LONGEST letters; spaces only between words */
{
    static const struct { unsigned short u; const char *t; } swap[] = { {0x2018,"'"}, {0x2019,"'"}, {0x201c,"\""}, {0x201d,"\""},
        {0x2010,"-"}, {0x2011,"-"}, {0x2012,"-"}, {0x2013,"-"}, {0x2014,"-"}, {0x2022,"-"}, {0x2026,"..."}, {0x20ac,"EUR "}, {0x152,"OE"}, {0x153,"oe"} };
    int n = 0, code = 1, i, space = 0;
    if (end - p >= 12 && !memcmp(p, "<![CDATA[", 9)) { const char *q = find(p, end, "]]>"); p += 9; code = 0; if (q) end = q; }
    while (p < end && n < LONGEST) {
        unsigned long c = letter(&p, end, code);
        char one[2] = { 0, 0 }; const char *t = one;
        if ((c > 32 && c < 127) || (c > 160 && c < 256)) one[0] = c;
        else if (c <= 32 || (c >= 127 && c <= 160)) { space = 1; continue; }
        else {
            if (c >= 0x100 && c < 0x180) one[0] = plain[c - 0x100];
            for (i = 0; i < (int)(sizeof swap / sizeof *swap); i++) if (swap[i].u == c) t = swap[i].t;
        }
        if (!*t) continue;
        if (space && n) to[n++] = ' ';
        for (space = 0; *t && n < LONGEST; t++) if (*t == ' ') space = 1; else to[n++] = *t;
    }
    to[n] = 0;
}

static const char *inside(const char *p, const char *end, const char *open, const char *close, const char **stop)
{
    if (!(p = find(p, end, open))) return NULL;
    p += strlen(open);
    return (*stop = find(p, end, close)) ? p : NULL;
}

static const char *heading(const char *p, const char *end, const char *name)    /* name with its first letters in small */
{
    int n = strlen(name), i;
    while ((p = find(p, end, "\r\n"))) {
        p += 2;
        for (i = 0; i < n && p + i < end && (p[i] | 32) == (name[i] | 32); i++) ;
        if (i == n) return p + n;
    }
    return NULL;
}

/* NULL = good, otherwise what is wrong. */
static const char *takeapart(struct news *w, const char *p, long len)
{
    const char *end = p + len, *body, *h, *item, *stop, *t, *tend; long now, year, size; int i;
    w->n = 0;
    if (len < 12 || memcmp(p, "HTTP/1.", 7) || !(body = find(p, end, "\r\n\r\n"))) return "the answer is not a web page";
    if (memcmp(p + 9, "200", 3)) return "the BBC says no (the address may have moved)";
    if ((h = heading(p, body, "content-length:")) && (size = number(&h, body)) >= 0 && end - (body + 4) < size) return "the answer broke off";
    if (!(h = heading(p, body, "date:")) || (now = minutes(h, body)) < 0) return "the answer has no date";
    h = find(h, body, ", ") + 2; number(&h, body); h += 4; year = number(&h, body);
    clocktext(w->when, now, year);
    for (p = body + 4; w->n < NEWSLINES && (item = inside(p, end, "<item>", "</item>", &stop)); p = stop) {
        char *to = w->line[w->n]; long age = 0;
        if (!(t = inside(item, stop, "<title>", "</title>", &tend))) continue;
        latin(to, t, tend);
        if ((t = inside(item, stop, "<pubDate>", "</pubDate>", &tend)) && (age = minutes(t, tend)) >= 0) age = now - age;
        for (i = 0; i < w->n && strcmp(w->line[i], to); i++) ;
        if (*to && i == w->n && age < OLDEST) w->n++;
    }
    return w->n ? NULL : "there are no headlines in the answer";
}
