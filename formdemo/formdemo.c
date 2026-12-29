/* FormDemo: a parts list. The example to copy for any program with a form, a list, menus and file windows.
   Works on Workbench 2.0 and later, and with any size of Workbench font. Parts you will want to reuse:
     make_form()    the gadgets, placed from the size of the font     form_to_part(), part_to_form()   read and fill the form
     menus[]        the menus and their short-cut keys                show_list()   how to change a list safely
     ask_file()     the Amiga's own Open and Save windows             ask()         a question with buttons
     progress()     a progress bar                                    main()        open, wait, tidy up */
#include <exec/types.h>
#include <exec/memory.h>
#include <intuition/intuition.h>
#include <intuition/gadgetclass.h>
#include <intuition/sghooks.h>
#include <devices/inputevent.h>
#include <utility/hooks.h>
#include <libraries/gadtools.h>
#include <libraries/asl.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/gadtools.h>
#include <proto/asl.h>
#include <clib/alib_protos.h>            /* NewList */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct Part {                           /* one line in the list */
    struct Node node;                   /* first: the list needs it; node.ln_Name is the text it shows */
    char name[40]; LONG number; UWORD kind; BOOL tested;
    char line[80];
};
enum { G_NAME = 1, G_NUMBER, G_KIND, G_TESTED, G_ADD, G_CHANGE, G_DELETE, G_LIST, G_COUNT };
enum { M_NEW = 1, M_OPEN, M_SAVE, M_SAVEAS, M_ABOUT, M_QUIT, M_ADD, M_CHANGE, M_DELETE };
static STRPTR kinds[] = { "Resistor", "Capacitor", "Valve", "Other", NULL };   /* a choice ends with NULL */

static struct NewMenu menus[] = {       /* the letter is the short-cut: right Amiga and that key */
    { NM_TITLE, "Project" },
    { NM_ITEM, "New", "N", 0, 0, (APTR)M_NEW }, { NM_ITEM, "Open...", "O", 0, 0, (APTR)M_OPEN },
    { NM_ITEM, "Save", "S", 0, 0, (APTR)M_SAVE }, { NM_ITEM, "Save As...", "A", 0, 0, (APTR)M_SAVEAS },
    { NM_ITEM, NM_BARLABEL }, { NM_ITEM, "About...", "?", 0, 0, (APTR)M_ABOUT },
    { NM_ITEM, NM_BARLABEL }, { NM_ITEM, "Quit", "Q", 0, 0, (APTR)M_QUIT },
    { NM_TITLE, "Edit" },
    { NM_ITEM, "Add", "D", 0, 0, (APTR)M_ADD }, { NM_ITEM, "Change", "H", 0, 0, (APTR)M_CHANGE },
    { NM_ITEM, "Delete", "K", 0, 0, (APTR)M_DELETE },
    { NM_END }
};

/* Big things are static, not inside a function: a program started from its icon has a stack of only 4 KB. */
static struct Screen *screen; static struct Window *win; static struct Gadget *gads, *gad[G_COUNT];
static struct Menu *menu; static struct FileRequester *req; static APTR vi;
static struct List parts; static LONG chosen = -1; static BOOL changed, running = TRUE;
static char path[300], title[340]; static WORD in_w, in_h, bar_y;

/* ---- questions and messages. buttons: "OK" or "Save|Don't save|Cancel": the last gives 0, the others 1, 2... */
static LONG ask(const char *text, const char *buttons)
{
    struct EasyStruct es = { sizeof es, 0, "Form Demo", (STRPTR)text, (STRPTR)buttons };
    return EasyRequestArgs(win, &es, NULL, NULL);
}
/* ---- the Amiga's file window. TRUE: path[] holds the chosen file */
static BOOL ask_file(BOOL save)
{
    if (!AslRequestTags(req, ASLFR_Window, (ULONG)win, ASLFR_SleepWindow, TRUE, ASLFR_DoSaveMode, save,
        ASLFR_TitleText, (ULONG)(save ? "Save the parts as" : "Open a parts list"), TAG_DONE)) return FALSE;
    if (!req->fr_File[0] || strlen(req->fr_Drawer) + strlen(req->fr_File) + 2 > sizeof path) return FALSE;
    strcpy(path, req->fr_Drawer); return AddPart(path, req->fr_File, sizeof path);
}
/* ---- the list */
static struct Part *part_at(LONG n)
{
    struct Node *x;
    if (n >= 0) for (x = parts.lh_Head; x->ln_Succ; x = x->ln_Succ) if (!n--) return (struct Part *)x;
    return NULL;
}
static void hide_list(void) { GT_SetGadgetAttrs(gad[G_LIST], win, NULL, GTLV_Labels, ~0, TAG_DONE); }  /* ALWAYS before changing the list */
static void show_list(void)                                                                         /* and this after it */
{
    BOOL no = !part_at(chosen);
    if (no) chosen = -1;
    GT_SetGadgetAttrs(gad[G_LIST], win, NULL, GTLV_Labels, (ULONG)&parts, GTLV_Selected, chosen, TAG_DONE);
    if (!no) GT_SetGadgetAttrs(gad[G_LIST], win, NULL, GTLV_MakeVisible, chosen, TAG_DONE);
    GT_SetGadgetAttrs(gad[G_CHANGE], win, NULL, GA_Disabled, no, TAG_DONE);
    GT_SetGadgetAttrs(gad[G_DELETE], win, NULL, GA_Disabled, no, TAG_DONE);
    sprintf(title, "Form Demo: %s%s", path[0] ? (char *)FilePart(path) : "no name yet", changed ? " (not saved)" : "");
    SetWindowTitles(win, title, (STRPTR)~0);
}
#define LINE_LETTERS 34     /* how long the text below can get: the list is made this wide. The whole window must fit in 640 dots = 80 letters */
static void set_line(struct Part *p) { sprintf(p->line, "%-18.18s %5d %s", p->name, p->number, kinds[p->kind]); p->node.ln_Name = p->line; }
static void forget_all(void) { struct Node *x; while ((x = RemHead(&parts))) FreeVec(x); chosen = -1; }
/* ---- the form */
static void part_to_form(struct Part *p)                                  /* NULL empties it */
{
    GT_SetGadgetAttrs(gad[G_NAME], win, NULL, GTST_String, (ULONG)(p ? p->name : ""), TAG_DONE);
    GT_SetGadgetAttrs(gad[G_NUMBER], win, NULL, GTIN_Number, p ? p->number : 0, TAG_DONE);
    GT_SetGadgetAttrs(gad[G_KIND], win, NULL, GTCY_Active, p ? p->kind : 0, TAG_DONE);
    GT_SetGadgetAttrs(gad[G_TESTED], win, NULL, GTCB_Checked, p ? p->tested : FALSE, TAG_DONE);
}
static BOOL form_to_part(struct Part *p)
{
    ULONG kind = 0, tick = 0;
    char *name = ((struct StringInfo *)gad[G_NAME]->SpecialInfo)->Buffer;     /* what is in the box now */
    if (!name[0]) { ask("Please type a name first.", "OK"); ActivateGadget(gad[G_NAME], win, NULL); return FALSE; }
    strncpy(p->name, name, sizeof p->name - 1); p->name[sizeof p->name - 1] = 0;
    p->number = ((struct StringInfo *)gad[G_NUMBER]->SpecialInfo)->LongInt;
    GT_GetGadgetAttrs(gad[G_KIND], win, NULL, GTCY_Active, (ULONG)&kind, TAG_DONE);      /* needs gadtools 39 = Workbench 3.0 */
    GT_GetGadgetAttrs(gad[G_TESTED], win, NULL, GTCB_Checked, (ULONG)&tick, TAG_DONE);
    p->kind = kind; p->tested = tick; set_line(p); return TRUE;
}
static void add(void)
{
    struct Part *p = AllocVec(sizeof *p, MEMF_CLEAR); LONG n = 0; struct Node *x;
    if (!p) { ask("There is not enough memory.", "OK"); return; }
    if (!form_to_part(p)) { FreeVec(p); return; }
    hide_list(); AddTail(&parts, &p->node); for (x = parts.lh_Head; x->ln_Succ; x = x->ln_Succ) n++;
    chosen = -1; changed = TRUE; show_list(); GT_SetGadgetAttrs(gad[G_LIST], win, NULL, GTLV_MakeVisible, n - 1, TAG_DONE);
    part_to_form(NULL); ActivateGadget(gad[G_NAME], win, NULL);
}
static void change(void)
{
    struct Part *p = part_at(chosen); if (!p) return;
    hide_list(); if (form_to_part(p)) changed = TRUE;
    show_list();
}
static void del(void)
{
    struct Part *p = part_at(chosen); if (!p) return;
    hide_list(); Remove(&p->node); FreeVec(p); chosen = -1; changed = TRUE; show_list(); part_to_form(NULL);
}
/* ---- a progress bar at the bottom of the window. all = 0 wipes it */
static void progress(LONG done, LONG all)
{
    WORD x = win->BorderLeft + 8, y = win->BorderTop + bar_y, w = in_w - 16, h = 8, now = all ? (LONG)w * done / all : 0;
    if (now > 0) { SetAPen(win->RPort, 3); RectFill(win->RPort, x, y, x + now - 1, y + h - 1); }
    if (now < w) { SetAPen(win->RPort, 0); RectFill(win->RPort, x + now, y, x + w - 1, y + h - 1); }
}
/* ---- files: one part on a line, with tabs between */
static BOOL save(BOOL as)                                                 /* FALSE: it was not saved */
{
    static char old[300]; BPTR f; struct Node *x; BOOL ok = TRUE; LONG n = 0, all = 0;
    strcpy(old, path);
    if (as || !path[0]) {
        if (!ask_file(TRUE)) { strcpy(path, old); return FALSE; }
        if ((f = Lock(path, ACCESS_READ))) { UnLock(f); if (!ask("There is a file with that name already.", "Replace it|Cancel")) { strcpy(path, old); return FALSE; } }
    }
    if (!(f = Open(path, MODE_NEWFILE))) { ask("The file could not be written.", "OK"); strcpy(path, old); show_list(); return FALSE; }
    for (x = parts.lh_Head; x->ln_Succ; x = x->ln_Succ) all++;
    for (x = parts.lh_Head; ok && x->ln_Succ; x = x->ln_Succ) {
        static char line[100]; struct Part *p = (struct Part *)x;
        sprintf(line, "%s\t%d\t%d\t%d\n", p->name, p->number, p->kind, p->tested);
        ok = Write(f, line, strlen(line)) == strlen(line); progress(++n, all);
    }
    if (!Close(f)) ok = FALSE;                                            /* a full disk often shows up only here */
    progress(0, 0);
    if (ok) changed = FALSE; else ask("Not everything was written. Is the disk full?", "OK");
    show_list(); return ok;
}
static BOOL may_lose(void)                                                /* before New, Open and Quit */
{
    LONG a;
    if (!changed) return TRUE;
    a = ask("The list has changed since you saved it.", "Save|Don't save|Cancel");
    return a == 1 ? save(FALSE) : a == 2;
}
static void load(void)
{
    static char line[200], old[300]; BPTR f; BOOL odd = FALSE;
    if (!may_lose()) return;
    strcpy(old, path); if (!ask_file(FALSE)) { strcpy(path, old); return; }
    if (!(f = Open(path, MODE_OLDFILE))) { ask("The file could not be opened.", "OK"); strcpy(path, old); return; }
    hide_list(); forget_all();
    while (FGets(f, line, sizeof line)) {                                 /* never trust what is in a file: check it */
        char *a = strchr(line, '\t'), *b = a ? strchr(a + 1, '\t') : NULL, *c = b ? strchr(b + 1, '\t') : NULL; struct Part *p; LONG k;
        if (!c || a == line || (k = atol(b + 1)) < 0 || k > 3) { odd = TRUE; continue; }
        if (!(p = AllocVec(sizeof *p, MEMF_CLEAR))) { odd = TRUE; break; }
        *a = 0; strncpy(p->name, line, sizeof p->name - 1); p->number = atol(a + 1); p->kind = k; p->tested = atol(c + 1) != 0;
        set_line(p); AddTail(&parts, &p->node);
    }
    Close(f); changed = FALSE; show_list(); part_to_form(NULL);
    if (odd) ask("Some lines of this file could not be understood.\nThey were left out.", "OK");
}
/* ---- without this the menu short-cuts do not work while the cursor is in a text box: it would type the letter */
static ULONG keys(register struct Hook *h __asm("a0"), register struct SGWork *w __asm("a2"), register ULONG *what __asm("a1"))
{
    if (*what != SGH_KEY) return 0;
    if (w->IEvent->ie_Qualifier & IEQUALIFIER_RCOMMAND) w->Actions = (w->Actions & ~(SGA_USE | SGA_BEEP)) | SGA_END | SGA_REUSE;   /* leave the box, give the key to the menu */
    return ~0;
}
static struct Hook key_hook = { { 0 }, (ULONG (*)())keys };
/* ---- the window's contents, placed from the size of the letters */
static struct Gadget *make(ULONG kind, struct Gadget *g, WORD id, const char *text, WORD x, WORD y, WORD w, WORD h, ULONG place, ...)
{
    struct NewGadget ng; va_list tags;                                    /* a real va_list: taking the address of an argument goes wrong */
    memset(&ng, 0, sizeof ng); ng.ng_LeftEdge = screen->WBorLeft + x; ng.ng_TopEdge = screen->WBorTop + screen->Font->ta_YSize + 1 + y;
    ng.ng_Width = w; ng.ng_Height = h; ng.ng_GadgetText = (STRPTR)text; ng.ng_TextAttr = screen->Font; ng.ng_GadgetID = id; ng.ng_Flags = place; ng.ng_VisualInfo = vi;
    va_start(tags, place); g = gad[id] = CreateGadgetA(kind, g, &ng, (struct TagItem *)tags); va_end(tags); return g;
}
#define LABEL_LETTERS 6      /* the longest text in front of a box ("Number"): count it again when you change the labels */
static BOOL make_form(void)
{
    WORD fw = screen->RastPort.TxWidth, fh = screen->Font->ta_YSize, row = fh + 10, lab = fw * LABEL_LETTERS + 20, w = fw * 20, y = 8, bw = (lab + w - 16) / 3, lx = lab + w + 20, lw = fw * LINE_LETTERS + 26;
    struct Gadget *g = CreateContext(&gads);
    g = make(STRING_KIND, g, G_NAME, "_Name", lab, y, w, fh + 6, PLACETEXT_LEFT, GTST_MaxChars, 39, GTST_EditHook, (ULONG)&key_hook, GT_Underscore, '_', TAG_DONE); y += row;
    g = make(INTEGER_KIND, g, G_NUMBER, "N_umber", lab, y, w, fh + 6, PLACETEXT_LEFT, GTIN_MaxChars, 5, GTIN_EditHook, (ULONG)&key_hook, GT_Underscore, '_', TAG_DONE); y += row;
    g = make(CYCLE_KIND, g, G_KIND, "Kind", lab, y, w, fh + 6, PLACETEXT_LEFT, GTCY_Labels, (ULONG)kinds, TAG_DONE); y += row;
    g = make(CHECKBOX_KIND, g, G_TESTED, "Tested", lab, y, 26, fh + 3, PLACETEXT_RIGHT, GTCB_Scaled, TRUE, TAG_DONE); y += row + 4;
    g = make(BUTTON_KIND, g, G_ADD, "Add", 8, y, bw, fh + 6, PLACETEXT_IN, TAG_DONE);
    g = make(BUTTON_KIND, g, G_CHANGE, "Change", 12 + bw, y, bw, fh + 6, PLACETEXT_IN, GA_Disabled, TRUE, TAG_DONE);
    g = make(BUTTON_KIND, g, G_DELETE, "Delete", 16 + 2 * bw, y, bw, fh + 6, PLACETEXT_IN, GA_Disabled, TRUE, TAG_DONE); y += row;
    g = make(LISTVIEW_KIND, g, G_LIST, NULL, lx, 8, lw, y - 12, 0, GTLV_Labels, (ULONG)&parts, GTLV_ShowSelected, 0, TAG_DONE);   /* a NULL there = show the chosen line */
    bar_y = y + 2; in_w = lx + lw + 8; in_h = y + 14;
    return g != NULL;                                                     /* one that fails makes all after it NULL too */
}
static void do_menu(UWORD code)
{
    while (code != MENUNULL && running) {                                 /* more than one can be chosen at once */
        struct MenuItem *it = ItemAddress(menu, code); if (!it) break;
        code = it->NextSelect;
        switch ((ULONG)GTMENUITEM_USERDATA(it)) {
        case M_NEW: if (may_lose()) { hide_list(); forget_all(); path[0] = 0; changed = FALSE; show_list(); part_to_form(NULL); } break;
        case M_OPEN: load(); break;
        case M_SAVE: save(FALSE); break;
        case M_SAVEAS: save(TRUE); break;
        case M_ABOUT: ask("Form Demo\nAn example with a form, a list, menus and files.", "OK"); break;
        case M_QUIT: if (may_lose()) running = FALSE; break;
        case M_ADD: add(); break;
        case M_CHANGE: change(); break;
        case M_DELETE: del(); break;
        }
    }
}
int main(void)
{
    struct IntuiMessage *msg; int result = 20; const char *failed;
    NewList(&parts);
    /* The compiler opens the system libraries for us before main() runs. */
    failed = "the form"; if (!(screen = LockPubScreen(NULL)) || !(vi = GetVisualInfo(screen, TAG_DONE)) || !make_form()) goto done;
    failed = "the menus"; if (!(menu = CreateMenus(menus, TAG_DONE)) || !LayoutMenus(menu, vi, GTMN_NewLookMenus, TRUE, TAG_DONE)) goto done;
    failed = "the file window"; if (!(req = AllocAslRequestTags(ASL_FileRequest, ASLFR_InitialDrawer, (ULONG)"PROGDIR:", TAG_DONE))) goto done;
    failed = "the window"; win = OpenWindowTags(NULL, WA_Title, (ULONG)"Form Demo", WA_Left, 10, WA_Top, 30, WA_InnerWidth, in_w, WA_InnerHeight, in_h,
        WA_AutoAdjust, TRUE, WA_Gadgets, (ULONG)gads, WA_PubScreen, (ULONG)screen, WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_CloseGadget, TRUE,
        WA_Activate, TRUE, WA_NewLookMenus, TRUE, WA_SmartRefresh, TRUE,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_REFRESHWINDOW | IDCMP_MENUPICK | IDCMP_VANILLAKEY | STRINGIDCMP | CYCLEIDCMP | CHECKBOXIDCMP | BUTTONIDCMP | LISTVIEWIDCMP, TAG_DONE);
    if (!win) goto done;
    SetMenuStrip(win, menu); GT_RefreshWindow(win, NULL); show_list(); ActivateGadget(gad[G_NAME], win, NULL);
    while (running) {                                                     /* sleeps until the user does something */
        WaitPort(win->UserPort);
        while (running && (msg = GT_GetIMsg(win->UserPort))) {
            ULONG cls = msg->Class; UWORD code = msg->Code; struct Gadget *g = (struct Gadget *)msg->IAddress;
            GT_ReplyIMsg(msg);                                            /* copy first, then answer, then act */
            if (cls == IDCMP_CLOSEWINDOW) { if (may_lose()) running = FALSE; }
            else if (cls == IDCMP_REFRESHWINDOW) { GT_BeginRefresh(win); GT_EndRefresh(win, TRUE); }
            else if (cls == IDCMP_MENUPICK) do_menu(code);
            else if (cls == IDCMP_VANILLAKEY) { if (code == 'n') ActivateGadget(gad[G_NAME], win, NULL); else if (code == 'u') ActivateGadget(gad[G_NUMBER], win, NULL); }
            else if (cls == IDCMP_GADGETUP) switch (g->GadgetID) {
                case G_LIST: chosen = code; show_list(); part_to_form(part_at(chosen)); break;
                case G_ADD: add(); break;
                case G_CHANGE: change(); break;
                case G_DELETE: del(); break;
            }
        }
    }
    result = 0; failed = NULL;
done:   /* AmigaOS does not tidy up after a program: give everything back, in reverse order. */
    if (failed) { static char t[80]; sprintf(t, "Form Demo could not make %s.", failed); ask(t, "OK"); }
    if (win) { ClearMenuStrip(win); CloseWindow(win); }
    if (req) FreeAslRequest(req);
    if (menu) FreeMenus(menu);
    FreeGadgets(gads); FreeVisualInfo(vi); if (screen) UnlockPubScreen(NULL, screen);
    forget_all(); return result;
}
