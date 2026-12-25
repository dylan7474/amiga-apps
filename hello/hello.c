/* Hello World in a Workbench window. Works on Workbench 2.0 and later. */
#include <exec/types.h>
#include <intuition/intuition.h>
#include <libraries/gadtools.h>
#include <proto/exec.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/gadtools.h>
#include <stdio.h>
#include <string.h>

#define WIDTH  300
#define HEIGHT 90
#define GAD_OK 1

int main(void)
{
    static const char text[] = "Hello World from C!";
    struct Screen *screen = NULL;
    struct Window *win = NULL;
    struct Gadget *gads = NULL, *g;
    APTR vi = NULL;
    int result = 20;                    /* 20 = failed, 0 = all well */

    /* The compiler opens the system libraries for us before main() runs. */
    screen = LockPubScreen(NULL);       /* the Workbench screen */
    if (!screen) goto done;
    vi = GetVisualInfo(screen, TAG_DONE);
    g = CreateContext(&gads);
    if (!vi || !g) goto done;

    {
        struct NewGadget ng;
        memset(&ng, 0, sizeof ng);
        ng.ng_LeftEdge   = screen->WBorLeft + (WIDTH - 100) / 2;
        ng.ng_TopEdge    = screen->WBorTop + screen->Font->ta_YSize + 1 + 55;
        ng.ng_Width      = 100;
        ng.ng_Height     = screen->Font->ta_YSize + 6;
        ng.ng_GadgetText = (STRPTR)"OK";
        ng.ng_TextAttr   = screen->Font;
        ng.ng_GadgetID   = GAD_OK;
        ng.ng_Flags      = PLACETEXT_IN;
        ng.ng_VisualInfo = vi;
        g = CreateGadget(BUTTON_KIND, g, &ng, TAG_DONE);
        if (!g) goto done;
    }

    win = OpenWindowTags(NULL,
        WA_Title,       (ULONG)"My first Amiga program",
        WA_Left,        100,
        WA_Top,         60,
        WA_InnerWidth,  WIDTH,
        WA_InnerHeight, HEIGHT,
        WA_Gadgets,     (ULONG)gads,
        WA_PubScreen,   (ULONG)screen,
        WA_DragBar,     TRUE,
        WA_DepthGadget, TRUE,
        WA_CloseGadget, TRUE,
        WA_Activate,    TRUE,
        WA_IDCMP,       IDCMP_CLOSEWINDOW | IDCMP_REFRESHWINDOW | BUTTONIDCMP,
        TAG_DONE);
    if (!win) goto done;
    GT_RefreshWindow(win, NULL);

    SetAPen(win->RPort, 1);
    Move(win->RPort,
         win->BorderLeft + (WIDTH - TextLength(win->RPort, text, sizeof text - 1)) / 2,
         win->BorderTop + 30);
    Text(win->RPort, text, sizeof text - 1);

    printf("Hello World: window is open\n");
    fflush(stdout);

    /* Sleep until the user does something: never loop without waiting. */
    {
        BOOL running = TRUE;
        while (running) {
            struct IntuiMessage *msg;
            WaitPort(win->UserPort);
            while ((msg = GT_GetIMsg(win->UserPort)) != NULL) {
                ULONG cls = msg->Class;
                GT_ReplyIMsg(msg);
                if (cls == IDCMP_CLOSEWINDOW || cls == IDCMP_GADGETUP)
                    running = FALSE;
                else if (cls == IDCMP_REFRESHWINDOW) {
                    GT_BeginRefresh(win);
                    GT_EndRefresh(win, TRUE);
                }
            }
        }
    }
    printf("Goodbye\n");
    result = 0;

done:   /* AmigaOS does not tidy up after a program: free everything, in reverse. */
    if (win) CloseWindow(win);
    FreeGadgets(gads);
    FreeVisualInfo(vi);
    if (screen) UnlockPubScreen(NULL, screen);
    return result;
}
