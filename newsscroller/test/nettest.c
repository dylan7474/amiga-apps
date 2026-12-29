/* The network part alone, on the real Amiga, in text: twice, with the time it takes. */
#include <stdio.h>
#include <proto/dos.h>
#include "../net.h"
static struct news n;
int main(void)
{
    static volatile int quit; struct DateStamp a, b; int i;
    for (i = 0; i < 2; i++) {
        const char *wrong;
        DateStamp(&a); wrong = getnews(&n, &quit); DateStamp(&b);
        printf("%s: %d headlines, %s, %ld/50 seconds\n", wrong ? wrong : "good", n.n, n.when,
            (long)((b.ds_Minute - a.ds_Minute) * 3000 + b.ds_Tick - a.ds_Tick));
        if (wrong) return 10;
    }
    for (i = 0; i < 3; i++) printf("%s\n", n.line[i]);
    return 0;
}
