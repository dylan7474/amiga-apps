/* Reads the JSON text of dump1090 and works out where each aircraft is.
   Plain C with whole numbers only, so it can be tested on any computer. */
#include <string.h>
#include "planes.h"
#include "tables.h"

static const char *space(const char *p) { while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++; return p; }

static const char *string(const char *p, char *out, int size)    /* p is at the first quote */
{
    int n = 0;
    for (p++; *p && *p != '"'; p++) {
        if (*p == '\\' && p[1]) p++;
        if (out && n < size - 1) out[n++] = *p >= ' ' && *p < 127 ? *p : '?';
    }
    if (out) out[n] = 0;
    return *p ? p + 1 : p;
}

static const char *skip(const char *p)          /* past one value of any kind */
{
    int depth = 0;
    for (;;) {
        p = space(p);
        if (!*p) return p;
        if (*p == '"') p = string(p, 0, 0);
        else if (*p == '{' || *p == '[') { depth++; p++; continue; }
        else if (*p == '}' || *p == ']') { if (!depth) return p; depth--; p++; }
        else if (*p == ',' || *p == ':') { if (!depth) return p; p++; continue; }
        else while (*p && !strchr(",:]} \r\n\t", *p)) p++;
        if (!depth) return p;
    }
}

static long number(const char *p, int places)   /* 53.475998 with 6 places = 53475998 */
{
    long v = 0;
    int minus = 0, digits = 0;
    if (*p == '-') { minus = 1; p++; }
    if (*p < '0' || *p > '9') return NOTHING;
    for (; *p >= '0' && *p <= '9'; p++) if (digits++ < 7) v = v * 10 + *p - '0';
    if (*p == '.') p++; else p = "";
    for (; places > 0; places--) { v *= 10; if (*p >= '0' && *p <= '9') v += *p++ - '0'; }
    return minus ? -v : v;
}

/* Walks through one { "name" : value, ... }, p is at the {.  Returns the place after it. */
static const char *object(const char *p, struct Plane *a, int *found)
{
    char name[16];
    *found = 0;
    for (p++;;) {
        p = space(p);
        if (*p == ',') { p++; continue; }
        if (*p != '"') break;
        p = space(string(p, name, sizeof name));
        if (*p != ':') break;
        p = space(p + 1);
        if (!strcmp(name, "hex") && *p == '"') string(p, a->hex, sizeof a->hex);
        else if (!strcmp(name, "flight") && *p == '"') string(p, a->flight, sizeof a->flight);
        else if (!strcmp(name, "lat")) { a->lat = number(p, 6); *found |= a->lat != NOTHING; }
        else if (!strcmp(name, "lon")) { a->lon = number(p, 6); *found |= 2 * (a->lon != NOTHING); }
        else if (!strcmp(name, "alt_baro")) a->alt = *p == '"' ? 0 : number(p, 0);      /* "ground" */
        else if (!strcmp(name, "gs")) a->speed = number(p, 0);
        else if (!strcmp(name, "track")) a->track = number(p, 0);
        p = skip(p);
    }
    return *p == '}' ? p + 1 : p;
}

static void clear(struct Plane *a)
{
    memset(a, 0, sizeof *a);
    a->alt = a->speed = a->track = NOTHING;
}

int parse_planes(const char *text, struct Plane *list, int max)
{
    const char *p = strstr(text, "\"aircraft\"");
    int n = 0, found, i;
    if (!p || !(p = strchr(p, '['))) return -1;
    for (p++;;) {
        p = space(p);
        if (*p == ',') { p++; continue; }
        if (*p == ']') return n;
        if (*p != '{') return -1;               /* cut off or not JSON: do not trust it */
        if (n < max) {
            clear(&list[n]);
            p = object(p, &list[n], &found);
            for (i = strlen(list[n].flight); i > 0 && list[n].flight[i - 1] == ' '; ) list[n].flight[--i] = 0;
            if (found == 3) n++;
        } else p = skip(p);
    }
}

int parse_place(const char *text, long *lat, long *lon)
{
    struct Plane a;
    int found;
    clear(&a);
    if (*(text = space(text)) != '{') return 0;
    object(text, &a, &found);
    *lat = a.lat; *lon = a.lon;
    return found == 3;
}

/* ---- where it is ---- */

long root(unsigned long v)                      /* square root, whole number */
{
    unsigned long r = 0, bit = 1UL << 30;
    while (bit > v) bit >>= 2;
    for (; bit; bit >>= 2) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; } else r >>= 1;
    }
    return r;
}

static long mul(long a, long b) { return (long)((long long)a * b >> 14); }      /* b: 16384 = 1 */
static long sine_of(long lat)                   /* lat in millionths of a degree */
{
    long d = lat / 1000000, rest = lat % 1000000;
    if (rest < 0) { rest += 1000000; d--; }
    d = (d + 720) % 360;
    return sine[d] + (sine[(d + 1) % 360] - sine[d]) * (rest / 1000) / 1000;
}

static int angle(long north, long east)         /* tenths of a degree, 0 = north, 900 = east */
{
    long n = north < 0 ? -north : north, e = east < 0 ? -east : east, big = n > e ? n : e, small = n > e ? e : n;
    long f, a;
    if (!big) return 0;
    f = small * 4096 / big;                     /* big is at most 160000: fits */
    a = arctan[f >> 4] + (f < 4096 ? (arctan[(f >> 4) + 1] - arctan[f >> 4]) * (f & 15) / 16 : 0);
    if (e > n) a = 900 - a;
    if (north < 0) a = 1800 - a;
    if (east < 0) a = 3600 - a;
    return a % 3600;
}

void work_out(struct Plane *p, long lat, long lon, long alert)
{
    long mid = lat + (p->lat - lat) / 2, de = p->lon - lon, diff, along, b;
    if (de > 180000000) de -= 360000000;
    if (de < -180000000) de += 360000000;
    /* one degree is 111.195 km = 11119.5 units: 0.0111195 for each millionth = 728.7 / 65536 */
    p->north = (long)((long long)(p->lat - lat) * 7287 / 655360);
    p->east = mul((long)((long long)de * 7287 / 655360), sine_of(mid + 90000000));
    if (p->north > 160000 || p->north < -160000 || p->east > 160000 || p->east < -160000) { p->dist = 999999; return; }
    p->dist = 4 * root((unsigned long)((p->north / 4) * (p->north / 4)) + (unsigned long)((p->east / 4) * (p->east / 4)));
    b = angle(p->north, p->east) - mul(de / 100000, sine_of(mid)) / 2;  /* the earth is round */
    p->bearing = (b + 7200) % 3600;
    p->inbound = 0; p->minutes = -1;
    if (p->track == NOTHING) return;
    /* flying on in a straight line, does it pass within the alert distance? */
    diff = (p->bearing / 10 + 180 - p->track) % 360;
    if (diff < 0) diff += 360;
    along = mul(p->dist, sine[(diff + 90) % 360]);
    b = mul(p->dist, sine[diff]);
    if (along > 0 && b <= alert && b >= -alert) {
        p->inbound = 1;
        if (p->speed > 0) p->minutes = (along * 60 + p->speed * 93) / (p->speed * 185);     /* 1 knot = 185.2 units an hour */
    }
}
