#define NEWSLINES 30
#define LONGEST 200
struct news { char line[NEWSLINES][LONGEST + 1]; int n; char when[16]; };
const char *getnews(struct news *to, volatile int *quit);      /* NULL = good, otherwise what is wrong */
