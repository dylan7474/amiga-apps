/* Aircraft from dump1090: shared by net.c (fetches), parse.c (reads) and radar.c (shows). */
#ifndef PLANES_H
#define PLANES_H
#define MAXPLANES 200
#define NOTHING -999999L
struct Plane {
    char hex[8], flight[10];
    long lat, lon;              /* in millionths of a degree */
    long alt, speed, track;     /* feet, knots, degrees; NOTHING = not known */
    long north, east;           /* these four are worked out by radar.c, distances in units of 10 m */
    long dist;
    short bearing;              /* tenths of a degree, seen from the aerial */
    short inbound, minutes;
};
int parse_planes(const char *text, struct Plane *list, int max);        /* how many, or -1 */
int parse_place(const char *text, long *lat, long *lon);                /* 1 = found */
void work_out(struct Plane *p, long lat, long lon, long alert);         /* alert in units of 10 m */
long root(unsigned long v);
#endif
