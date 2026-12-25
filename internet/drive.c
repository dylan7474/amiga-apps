/* Drive: puts a Windows (Samba) share on the Workbench.
   Drive SHARE [VOLUME] [WRITE]      for example  Drive 192.168.50.2/media Phobos
   Asks for the name and password. The password is not shown, and only its hash goes to
   smb2-handler, through a file in RAM: that is deleted as soon as the drive is there. */
#include <exec/types.h>
#include <dos/dos.h>
#include <dos/dosextens.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define LIST "RAM:drive.mountlist"

LONG SetMode(BPTR, LONG);

/* MD4 (RFC 1320) of one short message: Windows wants it of the password in 16 bit letters */
static ULONG rol(ULONG x, int n) { return x << n | x >> (32 - n); }
static void md4(const UBYTE *m, int len, UBYTE *out)
{
    static const int s[3][4] = { { 3, 7, 11, 19 }, { 3, 5, 9, 13 }, { 3, 9, 11, 15 } };
    static const int o3[16] = { 0, 8, 4, 12, 2, 10, 6, 14, 1, 9, 5, 13, 3, 11, 7, 15 };
    static UBYTE b[256];
    ULONG h[4] = { 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476 };
    int total = (len + 8) / 64 * 64 + 64, i, j;
    memset(b, 0, sizeof(b)); memcpy(b, m, len); b[len] = 0x80;
    b[total - 8] = len << 3; b[total - 7] = len >> 5;
    for (j = 0; j < total; j += 64) {
        ULONG v[4], x[16];
        memcpy(v, h, 16);
        for (i = 0; i < 16; i++) x[i] = b[j + i * 4] | b[j + i * 4 + 1] << 8 | (ULONG)b[j + i * 4 + 2] << 16 | (ULONG)b[j + i * 4 + 3] << 24;
        for (i = 0; i < 48; i++) {
            int r = i / 16, k = i & 15, a = (4 - (i & 3)) & 3;
            ULONG B = v[(a + 1) & 3], C = v[(a + 2) & 3], D = v[(a + 3) & 3], f;
            if (r == 0) f = ((B & C) | (~B & D)) + x[k];
            else if (r == 1) f = ((B & C) | (B & D) | (C & D)) + x[(k & 3) * 4 + k / 4] + 0x5a827999;
            else f = (B ^ C ^ D) + x[o3[k]] + 0x6ed9eba1;
            v[a] = rol(v[a] + f, s[r][i & 3]);
        }
        for (i = 0; i < 4; i++) h[i] += v[i];
    }
    for (i = 0; i < 16; i++) out[i] = h[i / 4] >> (i & 3) * 8;
    memset(b, 0, sizeof(b));
}

static void ask(const char *q, char *a, int size, int hide)
{
    BPTR in = Input();
    int n = 0;
    UBYTE c;
    printf("%s", q); fflush(stdout);
    if (hide) SetMode(in, 1);
    while (Read(in, &c, 1) == 1 && c != 10 && c != 13) {
        if (hide && c == 8) { if (n) n--; }
        else if (n < size - 1 && c >= 32) a[n++] = c;
    }
    a[n] = 0;
    if (hide) { SetMode(in, 0); printf("\n"); fflush(stdout); }
}

int main(int argc, char **argv)
{
    const char *vol = argc > 2 ? argv[2] : "Phobos";
    int write = argc > 3, i, n;
    char user[64], pass[100], cmd[120], hex[33];
    UBYTE wide[200], hash[16];
    BPTR f, lock;
    if (argc < 2) { printf("Drive server/share [volume] [write]\n"); return 5; }
    sprintf(cmd, "%s:", vol);
    ask("Name on the server: ", user, sizeof(user), 0);
    if (!user[0] || strpbrk(user, "\" *")) { printf("No name, or one with a space, * or \" in it.\n"); return 10; }
    ask("Password (not shown): ", pass, sizeof(pass), 1);
    n = strlen(pass);
    for (i = 0; i < n; i++) { wide[i * 2] = pass[i]; wide[i * 2 + 1] = 0; }
    md4(wide, n * 2, hash);
    memset(pass, 0, sizeof(pass)); memset(wide, 0, sizeof(wide));
    for (i = 0; i < 16; i++) sprintf(hex + i * 2, "%02X", hash[i]);

    if (!(f = Open(LIST, MODE_NEWFILE))) { printf("Cannot write to RAM:\n"); return 20; }
    FPrintf(f, "SMB0:\nHandler = AmiTCP:l/smb2-handler\nStackSize = 65536\nPriority = 5\nGlobVec = -1\n");
    FPrintf(f, "Startup = \"smb://%s USER=%s PASSWORD=ntlm:%s VOLUME=%s NOPASSWORDREQ%s\"\n#\n",
            (LONG)argv[1], (LONG)user, (LONG)hex, (LONG)vol, (LONG)(write ? "" : " READONLY"));
    Close(f);
    printf("Connecting to %s...\n", argv[1]); fflush(stdout);
    i = SystemTagList("C:Mount SMB0: FROM " LIST, NULL);
    {
        struct Process *me = (struct Process *)FindTask(NULL);
        APTR w = me->pr_WindowPtr;
        me->pr_WindowPtr = (APTR)-1;                    /* no "No disk present" question: we say it ourselves */
        lock = i == 0 ? Lock("SMB0:", ACCESS_READ) : 0; /* the first look at it makes the connection */
        me->pr_WindowPtr = w;
    }
    DeleteFile(LIST);
    if (!lock) {
        SystemTagList("C:Assign >NIL: SMB0: DISMOUNT", NULL);      /* so it can be tried again */
        printf("That did not work. Check the name and password, and try again.\n");
        return 20;
    }
    UnLock(lock);
    printf("%s: is on the Workbench%s.\n", vol, write ? "" : ", for reading only");
    return 0;
}
