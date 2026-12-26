#ifndef NET_H
#define NET_H
#include "planes.h"
/* What the fetching process hands over.  Read it between Forbid() and Permit(). */
extern struct Plane fetched[2][MAXPLANES];
extern volatile int fetched_now, fetched_count;         /* which list, how many aircraft in it */
extern volatile unsigned long fetched_turn;             /* goes up with every answer, good or bad */
extern const char *volatile net_problem;                /* NULL = all is well */
extern volatile long home_lat, home_lon;
extern volatile int home_known;
int net_start(const char *address);     /* http://192.168.1.2:8080/data */
void net_stop(void);
#endif
