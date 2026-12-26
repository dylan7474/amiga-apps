/* Terminal: a modern terminal for the Amiga.     Terminal [name@computer [command]]
   vt.h = what is on the screen, glyphs.h = signs the Amiga's fonts lack, this file = window, keys, mouse and the connection.
   The SSH program (TermSSH, a changed bebbossh) runs behind file handles that lead to this program: it asks for keys and
   writes text with DOS packets, just as if this were a console window. Any other AmigaDOS command would work in the same way. */
#include <exec/types.h>
#include <exec/memory.h>
#include <dos/dos.h>
#include <dos/dosextens.h>
#include <dos/dostags.h>
#include <dos/var.h>
#include <intuition/intuition.h>
#include <libraries/gadtools.h>
#include <libraries/asl.h>
#include <libraries/iffparse.h>
#include <devices/inputevent.h>
#include <devices/timer.h>
#include <graphics/gfxmacros.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/intuition.h>
#include <proto/graphics.h>
#include <proto/gadtools.h>
#include <proto/diskfont.h>
#include <proto/keymap.h>
#include <proto/asl.h>
#include <proto/iffparse.h>
#include <clib/alib_protos.h>
#include "vt.h"
#include "glyphs.h"

#define PREFS  "ENVARC:Terminal.prefs"
#define PLACES "ENVARC:Terminal.places"
#define PASTE  30000
struct Library *GadToolsBase, *DiskfontBase, *AslBase, *KeymapBase, *IFFParseBase;
unsigned long __stack = 32768;

static struct Window *win; static struct Screen *scr, *own; static APTR vi; static struct Menu *menu;
static struct TextFont *font, sfont; static u8 *sdata; static u32 sloc[257]; static LONG ssize; static u16 slotch[256]; static u8 slot[1024]; static int slots;
static char fontname[64] = "topaz.font"; static struct TextAttr ta = { (STRPTR)fontname, 8, 0, 0 };
static LONG wx = -1, wy, ww, wh, full = 1, x0, y0, cw, ch, base;
static LONG pen[NCOL], mine[NCOL]; static BOOL got[NCOL];
static int look, curon, curx, cury, quit, again, sel, sx0, sy0, sx1, sy1; static BOOL relook;

/* ---- the connection ---- */
enum { ASK, RUN, ENDED };
static int state = ENDED, raw, dead, opens;
static struct MsgPort *port; static struct Process *me; static struct Task *client; static LONG donesig = -1;
static u8 inq[PASTE + 4000]; static LONG inlen; static char ans[20], pri[8]; static int anslen, asked, prilen, sized;        /* sized: the session has started and knows our size */
static char line[400]; static int linelen;
static struct DosPacket *rd, *wc; static LONG wcticks;
static char place[200], cmd[700], shcmd[300], *what; static char places[9][100]; static int nplaces;
static struct MsgPort *tp; static struct timerequest *tr; static BOOL timer, ticking;

static void say(const char *t) { struct EasyStruct e = { sizeof(e), 0, (STRPTR)"Terminal", (STRPTR)t, (STRPTR)"OK" }; EasyRequestArgs(win, &e, NULL, NULL); }
static void show(const char *t) { vt((const u8 *)t, strlen(t)); }
static void give(void) {                         /* keys to a program that waits for them */
  LONG n;
  if (rd) { char *b = (char *)rd->dp_Arg2; LONG room = rd->dp_Arg3; struct DosPacket *p = rd;
    if (anslen) { n = anslen < room ? anslen : room; memcpy(b, ans, n); anslen -= n; memmove(ans, ans + n, anslen); }
    else if (prilen && raw && (room == 1 || prilen < 4)) { n = prilen < room ? prilen : room; memcpy(b, pri, n); prilen -= n; memmove(pri, pri + n, prilen); }
    else if (inlen) { n = inlen < room ? inlen : room; CopyMem(inq, b, n); inlen -= n; memmove(inq, inq + n, inlen); }
    else if (dead || (prilen && raw)) n = 0; else return;
    rd = NULL; ReplyPkt(p, n, 0); }
  if (wc && (inlen || anslen || prilen || dead)) { struct DosPacket *p = wc; wc = NULL; ReplyPkt(p, DOSTRUE, 0); }
}
static void wake(void) { give(); if (client && state == RUN) Signal(client, SIGBREAKF_CTRL_F); }
static void sendkeys(const char *s, LONG n) { if (inlen + n > (LONG)sizeof inq) return; CopyMem((APTR)s, inq + inlen, n); inlen += n; wake(); }
static void reply(const char *s, int n) { if (raw && state == RUN) sendkeys(s, n); }
static void answered(void);
static void typed(const char *s, LONG n) {       /* keys and pasted text */
  if (look) { look = 0; relook = TRUE; }
  if (state == ENDED) { if (*s == '\r') again = 1; else if (*s == 'n' || *s == 'N') again = 2; return; }
  if (raw) { sendkeys(s, n); return; }
  while (n--) { char c = *s++; BOOL echo = state == ASK || rd;     /* a line with simple editing. Shown only when a program asks: this may be a password typed too early */
    if (c == '\r' || c == '\n') { if (echo) show("\r\n"); if (state == ASK) { line[linelen] = 0; linelen = 0; answered(); return; } line[linelen++] = '\n'; { LONG k = linelen; linelen = 0; sendkeys(line, k); } }
    else if (c == 127 || c == 8) { if (linelen) { while (linelen > 1 && (line[linelen - 1] & 0xc0) == 0x80) linelen--; linelen--; if (echo) show("\b \b"); } }
    else if (c == 3) { if (state == ASK) quit = 1; else if (client) Signal(client, SIGBREAKF_CTRL_C); }
    else if (((u8)c >= 32) && linelen < 380) { line[linelen++] = c; if (echo) vt((u8 *)&c, 1); } }
}
static void packets(void) {
  struct Message *m;
  while ((m = GetMsg(port))) { struct DosPacket *p = (struct DosPacket *)m->mn_Node.ln_Name; LONG r = DOSTRUE, e = 0;
    switch (p->dp_Type) {
      case ACTION_WRITE: client = p->dp_Port->mp_SigTask; r = p->dp_Arg3;
        if (r == 4 && !memcmp((APTR)p->dp_Arg2, "\x9b" "0 q", 4)) { anslen = sprintf(ans, "\x9b" "1;1;%d;%d r", V.rows, V.cols); asked = sized = 1; }
        else { if (raw) vt((u8 *)p->dp_Arg2, r); else { u8 *s = (u8 *)p->dp_Arg2; LONG i; for (i = 0; i < r; i++) { if (s[i] == '\n') vt((u8 *)"\r", 1); vt(s + i, 1); } } sel = 0; } break;
      case ACTION_READ: client = p->dp_Port->mp_SigTask; if (rd) { r = 0; break; } rd = p; give(); if (rd && !raw && linelen) vt((u8 *)line, linelen); continue;
      case ACTION_WAIT_CHAR: client = p->dp_Port->mp_SigTask;
        if (inlen || anslen || (prilen && !asked) || dead) break;
        r = DOSFALSE; if (asked) { asked = 0; break; } if (p->dp_Arg1 < 20000 || wc) break; wc = p; wcticks = p->dp_Arg1 / 50000 + 1; continue;
      case ACTION_SCREEN_MODE: raw = p->dp_Arg1 != 0; if (raw && linelen) { LONG k = linelen; linelen = 0; sendkeys(line, k); } break;
      case ACTION_CHANGE_SIGNAL: break;
      case ACTION_DISK_INFO: case ACTION_INFO: { struct InfoData *d = (struct InfoData *)BADDR(p->dp_Type == ACTION_INFO ? p->dp_Arg2 : p->dp_Arg1); memset(d, 0, sizeof *d); d->id_DiskType = raw ? 0x52415700 : 0x434f4e00; d->id_VolumeNode = (BPTR)win; break; }
      case ACTION_FINDINPUT: case ACTION_FINDOUTPUT: case ACTION_FINDUPDATE: { struct FileHandle *h = (struct FileHandle *)BADDR(p->dp_Arg1); h->fh_Port = (struct MsgPort *)DOSTRUE; h->fh_Type = port; h->fh_Arg1 = 1; opens++; break; }
      case ACTION_END: opens--; break;
      case ACTION_SEEK: r = -1; e = ERROR_ACTION_NOT_KNOWN; break;
      default: r = DOSFALSE; e = ERROR_ACTION_NOT_KNOWN;
    }
    ReplyPkt(p, r, e);
  }
}
static BPTR handle(void) {
  struct FileHandle *h = AllocDosObject(DOS_FILEHANDLE, NULL); if (!h) return 0;
  h->fh_Type = port; h->fh_Port = (struct MsgPort *)DOSTRUE; h->fh_Arg1 = 1; opens++; return MKBADDR(h);
}
static BPTR hin, hout;
static void child(void) {                        /* a process of its own, for this program must go on answering */
  SetVar("TERM", "xterm-256color", -1, GVF_LOCAL_ONLY);
  SystemTags(cmd, SYS_Input, hin, SYS_Output, hout, NP_StackSize, 65536, NP_CopyVars, TRUE, TAG_DONE);
  Close(hin); Close(hout);
  Forbid(); Signal((struct Task *)me, 1UL << donesig);
}
static void start(void) {
  char dir[200]; BPTR l = GetProgramDir(); struct Process *pr;
  if (!l || !NameFromLock(l, dir, 180)) strcpy(dir, "PROGDIR:"); AddPart(dir, "TermSSH", 199);
  sprintf(cmd, "\"%s\" --noesc %s %s", dir, place, what ? what : ""); 
  raw = dead = inlen = anslen = asked = prilen = linelen = sized = 0; client = NULL; hin = handle(); hout = handle();
  show("\033c\033[1mConnecting to "); show(place); show("\033[0m\r\n"); state = RUN;
  pr = hin && hout ? CreateNewProcTags(NP_Entry, child, NP_Name, "Terminal connection", NP_StackSize, 8192, NP_CopyVars, TRUE, TAG_DONE) : NULL;
  if (!pr) { if (hin) FreeDosObject(DOS_FILEHANDLE, BADDR(hin)); if (hout) FreeDosObject(DOS_FILEHANDLE, BADDR(hout)); state = ENDED; show("Not enough memory.\r\n"); }
}
static void ended(void) {
  state = ENDED; client = NULL; raw = 0; if (rd) { ReplyPkt(rd, 0, 0); rd = NULL; } if (wc) { ReplyPkt(wc, DOSFALSE, 0); wc = NULL; }
  show("\033[?1049l\033[?25h\033[?1000l\033[?2004l\033[?2026l\033[?1l\033[r\033[0m"); vt((u8 *)"\033[999;1H\r\n", 10);
  show("\033[7m The connection has ended. \033[0m  Return = connect again,  N = another computer\r\n");
}
static void saveplaces(void) {
  BPTR f; int i, j; for (i = 0; i < nplaces; i++) if (!strcmp(places[i], place)) break; if (!i && nplaces) return;
  if (strlen(place) > 98) return; if (i == nplaces) { if (nplaces < 9) nplaces++; else i = 8; }
  for (j = i; j > 0; j--) strcpy(places[j], places[j - 1]); strcpy(places[0], place);
  if ((f = Open(PLACES, MODE_NEWFILE))) { for (i = 0; i < nplaces; i++) { FPuts(f, places[i]); FPutC(f, '\n'); } Close(f); }
}
static void ask(void) {
  int i; char b[160]; state = ASK; raw = 0; linelen = 0; what = NULL;
  show("\033c\r\n  \033[1mTerminal\033[0m\r\n\r\n");
  for (i = 0; i < nplaces; i++) { sprintf(b, "    \033[1m%d\033[0m  %s\r\n", i + 1, places[i]); show(b); }
  if (nplaces) show("\r\n  A number, or another name@computer: "); else show("  Which computer? Type name@computer: ");
}
static void answered(void) {
  char *s = line, *e; while (*s == ' ') s++; e = s + strlen(s); while (e > s && e[-1] == ' ') *--e = 0;
  if (*s >= '1' && *s <= '9' && !s[1] && *s - '1' < nplaces) strcpy(place, places[*s - '1']);
  else if (!strchr(s, '@') || strlen(s) > 98 || strpbrk(s, " \"*;<>|")) { if (*s) show("  It must look like name@computer. "); show("  Which computer? "); return; }
  else strcpy(place, s);
  saveplaces(); start();
}

/* ---- drawing ---- */
static BOOL newfont(const char *name, LONG size) {
  struct TextAttr a = { (STRPTR)name, size, 0, 0 }; struct TextFont *f = OpenDiskFont(&a); u8 *d; LONG mod, i, n;
  if (!f) return FALSE;
  if (f->tf_Flags & FPF_PROPORTIONAL || f->tf_XSize > 16 || f->tf_YSize > 32) { CloseFont(f); return FALSE; }
  mod = f->tf_XSize * 32; n = mod * f->tf_YSize; if (!(d = AllocMem(n, MEMF_CHIP | MEMF_CLEAR))) { CloseFont(f); return FALSE; }
  if (font) { WaitBlit(); CloseFont(font); FreeMem(sdata, ssize); }
  font = f; sdata = d; ssize = n; if (name != fontname) strcpy(fontname, name); ta.ta_YSize = size;
  cw = f->tf_XSize; ch = f->tf_YSize; base = f->tf_Baseline;
  memset(&sfont, 0, sizeof sfont); sfont.tf_Message.mn_Node.ln_Type = NT_FONT; sfont.tf_Message.mn_Node.ln_Name = (char *)"signs"; sfont.tf_YSize = ch; sfont.tf_XSize = cw; sfont.tf_Flags = FPF_DESIGNED; sfont.tf_Baseline = base; sfont.tf_BoldSmear = 1;
  sfont.tf_Accessors = 1; sfont.tf_LoChar = 0; sfont.tf_HiChar = 255; sfont.tf_CharData = d; sfont.tf_Modulo = mod; sfont.tf_CharLoc = sloc; for (i = 0; i < 257; i++) sloc[i] = (i < 256 ? i * cw : 0) << 16 | cw;
  memset(slotch, 0, sizeof slotch); slots = 0; return TRUE;
}
static int sign(u16 c, int *as) {                /* the place of a sign in our own font; -1 = use the letter in *as */
  static u16 r[34]; static u16 none[256]; static u8 noneas[256]; int s = slot[c & 1023], y, x;
  if (slotch[s] == c) return s; if (none[c & 255] == c) { *as = noneas[c & 255]; return -1; }
  if (!glyph(c, cw, ch, r, as)) { none[c & 255] = c; noneas[c & 255] = *as; return -1; }
  if (slots == 255) { memset(slotch, 0, sizeof slotch); slots = 0; }
  s = ++slots; slot[c & 1023] = s; slotch[s] = c; WaitBlit();
  for (y = 0; y < ch; y++) for (x = 0; x < cw; x++) { LONG k = s * cw + x; u8 *b = sdata + y * sfont.tf_Modulo + (k >> 3), m = 0x80 >> (k & 7); if (r[y] & 0x8000 >> x) *b |= m; else *b &= ~m; }
  return s;
}
static Cell *cells(int y) { int n; if (look > V.nback) look = V.nback; n = V.nback - look + y; return n < V.nback ? V.back[(V.hback + n) % BACK]->c : V.row[n - V.nback]->c; }
static int chosen(int y, int x) { int a = sy0 * 1000 + sx0, b = sy1 * 1000 + sx1, k = y * 1000 + x; if (a > b) { int t = a; a = b; b = t; } return sel && k >= a && k <= b; }
static void drawcells(int y, int a, int b) {
  struct RastPort *rp = win->RPort; Cell *c = cells(y); static char out[MAXC]; if (b >= V.cols) b = V.cols - 1;
  while (a <= b) { int at = c[a].at, fg = c[a].fg, bg = c[a].bg, s = chosen(y, a), n = 0, x = a, kind = -1;
    for (; x <= b && c[x].at == at && c[x].fg == fg && c[x].bg == bg && chosen(y, x) == s; x++) { int k = 0, o, as; u16 u = c[x].ch;
      if (!u) o = ' '; else if (u < 0x7f || (u >= 0xa0 && u < 0x100)) o = u; else if ((o = sign(u, &as)) >= 0) k = 1; else o = as;
      if (kind >= 0 && k != kind && !(o == ' ' && !k && kind == 1 && 0)) break; kind = k; out[n++] = o; }
    if (at & BOLD && fg < 8) fg += 8; if (at & DIM && (fg == FG || fg == 7 || fg == 15)) fg = 8;
    if (!(at & REV) != !s) { int t = fg; fg = bg; bg = t; } if (at & HIDE) fg = bg;
    { LONG f = pen[fg], g = pen[bg]; if (f == g && fg != bg && !(at & HIDE) && !(c[a].ch >= 0x2580 && c[a].ch < 0x25a0)) f = g == pen[BG] ? pen[FG] : pen[BG];       /* few colours: always readable */
      SetFont(rp, kind == 1 ? &sfont : font); SetSoftStyle(rp, (at & BOLD ? FSF_BOLD : 0) | (at & UNDER ? FSF_UNDERLINED : 0), FSF_BOLD | FSF_UNDERLINED); SetABPenDrMd(rp, f, g, JAM2); Move(rp, x0 + a * cw, y0 + y * ch + base); Text(rp, out, n); }
    a = x; }
}
static void cursor(void) { LONG x = x0 + curx * cw, y = y0 + cury * ch; SetDrMd(win->RPort, COMPLEMENT); SetWriteMask(win->RPort, 0xff); RectFill(win->RPort, x, y, x + cw - 1, y + ch - 1); SetDrMd(win->RPort, JAM2); curon = !curon; }
static void draw(void) {
  int y; if (curon) cursor();
  if (relook) { alldirty(); relook = FALSE; }
  if (look) { V.pend = 0; for (y = 0; y < V.rows; y++) if (V.d0[y] <= V.d1[y]) { drawcells(y, 0, V.cols - 1); clean(y); } return; }
  if (V.pend) { SetABPenDrMd(win->RPort, pen[FG], pen[BG], JAM2); ScrollRaster(win->RPort, 0, V.pend * ch, x0, y0 + V.ptop * ch, x0 + V.cols * cw - 1, y0 + (V.pbot + 1) * ch - 1); V.pend = 0; }
  for (y = 0; y < V.rows; y++) if (V.d0[y] <= V.d1[y]) { drawcells(y, V.d0[y], V.d1[y]); clean(y); }
  if (V.curs) { curx = V.x; cury = V.y; cursor(); }
  if (V.newtitle) { static char t[90]; sprintf(t, "%s", V.title); if (!full) SetWindowTitles(win, t, (STRPTR)~0); V.newtitle = 0; }
  if (V.bell) { V.bell = 0; DisplayBeep(scr); }
}
static void measure(void) {
  LONG w = win->Width - win->BorderLeft - win->BorderRight, h = win->Height - win->BorderTop - win->BorderBottom; int c = V.cols, r = V.rows;
  x0 = win->BorderLeft; y0 = win->BorderTop; if (w / cw > MAXC) w = MAXC * cw; if (h / ch > MAXR) h = MAXR * ch;
  SetAPen(win->RPort, pen[BG]); SetDrMd(win->RPort, JAM1); RectFill(win->RPort, x0, y0, win->Width - win->BorderRight - 1, win->Height - win->BorderBottom - 1);
  curon = 0; look = 0; sel = 0; if (!vtsize(w / cw, h / ch)) { quit = 1; return; } if (full) { x0 += (w % cw) / 2; y0 += (h % ch) / 2; }
  if (state == RUN && raw && sized && (c != V.cols || r != V.rows)) { memcpy(pri, "\x9b" "12;", prilen = 4); wake(); }
}

/* ---- copy and paste ---- */
static void copy(void) {
  struct IFFHandle *iff; int y, a = sy0 * 1000 + sx0, b = sy1 * 1000 + sx1; char *t, *o; if (!sel || !IFFParseBase || !(t = o = malloc(MAXR * (MAXC + 1)))) return; if (a > b) { int k = a; a = b; b = k; }
  for (y = a / 1000; y <= b / 1000; y++) { Cell *c = cells(y); int x = y == a / 1000 ? a % 1000 : 0, e = y == b / 1000 ? b % 1000 : V.cols - 1, as; char *from = o; static u16 r[34];
    for (; x <= e; x++) { u16 u = c[x].ch; if (!u) continue; if (u < 0x7f || (u >= 0xa0 && u < 0x100)) *o++ = u; else *o++ = glyph(u, 8, 8, r, &as) ? (u >= 0x2500 && u < 0x2580 ? (boxes[u - 0x2500] & 12 ? '-' : '|') : '*') : as; }
    if (e == V.cols - 1) while (o > from && o[-1] == ' ') o--; if (y < b / 1000) *o++ = '\n'; }
  if ((iff = AllocIFF())) { if ((iff->iff_Stream = (ULONG)OpenClipboard(0))) { InitIFFasClip(iff);
    if (!OpenIFF(iff, IFFF_WRITE)) { if (!PushChunk(iff, MAKE_ID('F','T','X','T'), ID_FORM, IFFSIZE_UNKNOWN) && !PushChunk(iff, 0, MAKE_ID('C','H','R','S'), IFFSIZE_UNKNOWN)) { WriteChunkBytes(iff, t, o - t); PopChunk(iff); PopChunk(iff); } CloseIFF(iff); }
    CloseClipboard((struct ClipboardHandle *)iff->iff_Stream); } FreeIFF(iff); }
  free(t); sel = 0; relook = TRUE;
}
static void paste(void) {
  struct IFFHandle *iff; char b[256], *t; LONG n, i, k = 0; if (!IFFParseBase || !(t = malloc(PASTE + 20))) return;
  if ((iff = AllocIFF())) { if ((iff->iff_Stream = (ULONG)OpenClipboard(0))) { InitIFFasClip(iff);
    if (!OpenIFF(iff, IFFF_READ)) { if (!StopChunk(iff, MAKE_ID('F','T','X','T'), MAKE_ID('C','H','R','S'))) while (!ParseIFF(iff, IFFPARSE_SCAN)) while ((n = ReadChunkBytes(iff, b, sizeof b)) > 0)
      for (i = 0; i < n && k < PASTE; i++) { u8 c = b[i]; if (c == '\n') c = '\r'; if (c >= 0xa0) { t[k++] = 0xc0 | c >> 6; t[k++] = 0x80 | (c & 63); } else if (c >= 32 || c == '\r' || c == '\t') t[k++] = c; } CloseIFF(iff); }
    CloseClipboard((struct ClipboardHandle *)iff->iff_Stream); } FreeIFF(iff); }
  if (k) { if (raw && V.paste) typed("\033[200~", 6); typed(t, k); if (raw && V.paste) typed("\033[201~", 6); } free(t);
}

/* ---- keys, mouse, menu ---- */
static void lookback(int n) { int o = look; look += n; if (look < 0) look = 0; if (look > V.nback || V.alt) look = V.alt ? 0 : V.nback; if (look != o) { sel = 0; relook = TRUE; } }
static void cur(int c, int sh, int alt, int ctrl) { char b[12]; int m = 1 + sh + alt * 2 + ctrl * 4; typed(b, m > 1 ? sprintf(b, "\033[1;%d%c", m, c) : sprintf(b, V.appkeys && raw ? "\033O%c" : "\033[%c", c)); }
static void wheel(int up) {
  char b[24]; int x = (win->MouseX - x0) / cw + 1, y = (win->MouseY - y0) / ch + 1, i;
  if (V.mouse && raw && !look) { if (V.sgr) typed(b, sprintf(b, "\033[<%d;%d;%dM", up ? 64 : 65, x, y)); } else if (V.alt) for (i = 0; i < 3; i++) cur(up ? 'A' : 'B', 0, 0, 0); else lookback(up ? 3 : -3);
}
static void setfont(int i);
static void key(struct IntuiMessage *m) {
  UWORD c = m->Code, q = m->Qualifier; int sh = !!(q & 3), alt = !!(q & (IEQUALIFIER_LALT | IEQUALIFIER_RALT)), ctrl = !!(q & IEQUALIFIER_CONTROL), page = V.rows - 1; struct InputEvent ie; char b[20]; LONG n, i;
  if (c & 0x80) return;
  switch (c) {
    case 0x4c: if (alt) typed("\033[5~", 4); else if (sh) lookback(page); else cur('A', 0, 0, ctrl); return;
    case 0x4d: if (alt) typed("\033[6~", 4); else if (sh) lookback(-page); else cur('B', 0, 0, ctrl); return;
    case 0x4e: if (sh) typed("\033[F", 3); else cur('C', 0, alt, ctrl); return; case 0x4f: if (sh) typed("\033[H", 3); else cur('D', 0, alt, ctrl); return;
    case 0x41: typed(alt ? "\033\177" : "\177", alt ? 2 : 1); return; case 0x46: typed("\033[3~", 4); return; case 0x45: typed("\033", 1); return;
    case 0x42: if (q & (IEQUALIFIER_LCOMMAND | IEQUALIFIER_RCOMMAND)) return; typed(sh ? "\033[Z" : "\t", sh ? 3 : 1); return;
    case 0x43: case 0x44: if (sh || alt) typed("\033\r", 2); else typed("\r", 1); return;
    case 0x48: if (sh) lookback(page); else typed("\033[5~", 4); return; case 0x49: if (sh) lookback(-page); else typed("\033[6~", 4); return; case 0x70: typed("\033[H", 3); return; case 0x71: typed("\033[F", 3); return;
    case 0x47: typed("\033[2~", 4); return; case 0x5f: typed("\033OP", 3); return; case 0x4b: typed("\033[23~", 5); return; case 0x6f: typed("\033[24~", 5); return;
    case 0x7a: wheel(1); return; case 0x7b: wheel(0); return; }
  if (c >= 0x50 && c <= 0x59) { static const char F[10][6] = { "\033OP", "\033OQ", "\033OR", "\033OS", "\033[15~", "\033[17~", "\033[18~", "\033[19~", "\033[20~", "\033[21~" }; typed(F[c - 0x50], strlen(F[c - 0x50])); return; }
  if (q & IEQUALIFIER_RCOMMAND) { if (c == 0x0c) setfont(-2); return; }
  memset(&ie, 0, sizeof ie); ie.ie_Class = IECLASS_RAWKEY; ie.ie_Code = c; ie.ie_Qualifier = q & ~IEQUALIFIER_LALT; ie.ie_EventAddress = m->IAddress ? *(APTR *)m->IAddress : NULL;
  if (ctrl && c == 0x40) { typed("\0", 1); return; }
  n = MapRawKey(&ie, (STRPTR)b, sizeof b, NULL); if (n > 0 && q & IEQUALIFIER_LALT && (u8)b[0] < 127) typed("\033", 1);
  for (i = 0; i < n; i++) { u8 k = b[i]; if (k >= 0xa0) { char u[2]; u[0] = 0xc0 | k >> 6; u[1] = 0x80 | (k & 63); typed(u, 2); } else if (k < 0x80) typed(b + i, 1); }
}
static void mouse(struct IntuiMessage *m) {
  static int held; char b[24]; int x = (m->MouseX - x0) / cw, y = (m->MouseY - y0) / ch, up = m->Code == SELECTUP; if (x < 0) x = 0; if (y < 0) y = 0; if (x >= V.cols) x = V.cols - 1; if (y >= V.rows) y = V.rows - 1;
  if (V.mouse && raw && !look && !(m->Qualifier & 3)) { if (V.sgr && m->Class == IDCMP_MOUSEBUTTONS && (up || m->Code == SELECTDOWN)) typed(b, sprintf(b, "\033[<0;%d;%d%c", x + 1, y + 1, up ? 'm' : 'M')); return; }
  if (m->Class == IDCMP_MOUSEMOVE) { if (held && (x != sx1 || y != sy1 || !sel)) { if (!sel && x == sx0 && y == sy0) return; sel = 1; sx1 = x; sy1 = y; relook = TRUE; } }
  else if (up) held = 0; else if (m->Code == SELECTDOWN) { held = 1; if (sel) { sel = 0; relook = TRUE; } sx0 = sx1 = x; sy0 = sy1 = y; }
}
static const struct { const char *label, *font; UBYTE size; } sizes[] = { { "Small", "topaz.font", 8 }, { "Medium", "topaz.font", 11 }, { "Large", "courier.font", 13 }, { "Very large", "courier.font", 18 } };
enum { M_NEW = 1, M_FULL, M_ABOUT, M_QUIT, M_COPY, M_PASTE, M_FONT, M_SIZE };
static struct NewMenu nm[] = { { NM_TITLE, "Terminal" }, { NM_ITEM, "Another computer...", "N", 0, 0, (APTR)M_NEW }, { NM_ITEM, "Full screen or window", "F", 0, 0, (APTR)M_FULL }, { NM_ITEM, "Help...", "H", 0, 0, (APTR)M_ABOUT }, { NM_ITEM, NM_BARLABEL }, { NM_ITEM, "Quit", "Q", 0, 0, (APTR)M_QUIT },
  { NM_TITLE, "Edit" }, { NM_ITEM, "Copy", "C", 0, 0, (APTR)M_COPY }, { NM_ITEM, "Paste", "V", 0, 0, (APTR)M_PASTE },
  { NM_TITLE, "Letters" }, { NM_ITEM, "Small", 0, 0, 0, (APTR)(M_SIZE + 0) }, { NM_ITEM, "Medium", 0, 0, 0, (APTR)(M_SIZE + 1) }, { NM_ITEM, "Large", 0, 0, 0, (APTR)(M_SIZE + 2) }, { NM_ITEM, "Very large", 0, 0, 0, (APTR)(M_SIZE + 3) }, { NM_ITEM, NM_BARLABEL }, { NM_ITEM, "Other font...", 0, 0, 0, (APTR)M_FONT }, { NM_END } };

static void loadprefs(void) {
  BPTR f = Open(PREFS, MODE_OLDFILE); char b[110]; int n, a[6];
  if (f) { if (FGets(f, b, 60)) { n = strlen(b); if (n && b[n - 1] == '\n') b[n - 1] = 0; strcpy(fontname, b); }
    if (FGets(f, b, 99) && sscanf(b, "%d %d %d %d %d %d", a, a + 1, a + 2, a + 3, a + 4, a + 5) == 6) { ta.ta_YSize = a[0]; full = a[1]; wx = a[2]; wy = a[3]; ww = a[4]; wh = a[5]; } Close(f); }
  if ((f = Open(PLACES, MODE_OLDFILE))) { while (nplaces < 9 && FGets(f, b, 99)) { n = strlen(b); if (n && b[n - 1] == '\n') b[--n] = 0; if (n) strcpy(places[nplaces++], b); } Close(f); }
}
static void saveprefs(void) {
  char b[160]; static char old[160]; BPTR f; if (win && !full) { wx = win->LeftEdge; wy = win->TopEdge; ww = win->Width; wh = win->Height; }
  sprintf(b, "%s\n%d %d %d %d %d %d\n", fontname, ta.ta_YSize, (int)full, (int)wx, (int)wy, (int)ww, (int)wh); if (!strcmp(b, old)) return; strcpy(old, b);
  if ((f = Open(PREFS, MODE_NEWFILE))) { FPuts(f, b); Close(f); }
}
static void setfont(int i) {
  if (i == -1) { struct FontRequester *r = AslBase ? AllocAslRequestTags(ASL_FontRequest, ASLFO_Window, win, ASLFO_TitleText, "Letters for Terminal", ASLFO_InitialName, fontname, ASLFO_InitialSize, ta.ta_YSize, ASLFO_FixedWidthOnly, TRUE, ASLFO_MinHeight, 6, ASLFO_MaxHeight, 32, TAG_DONE) : NULL;
    if (!r) return; if (AslRequest(r, NULL) && strlen(r->fo_Attr.ta_Name) < 60) { if (!newfont(r->fo_Attr.ta_Name, r->fo_Attr.ta_YSize)) say("Please choose a font with letters of equal width."); } FreeAslRequest(r); }
  else if (i < 0) return; else if (!newfont(sizes[i].font, sizes[i].size)) { say("That font could not be opened."); return; }
  measure(); saveprefs();
}
static void help(void) {
  static struct EasyStruct e = { sizeof(e), 0, (STRPTR)"Terminal", (STRPTR)"Terminal for the Amiga, version 1.1\n\nShift + Up, Down: look back, and forward again\nShift + Left, Right: start and end of the line\nAlt + Up, Down: Page Up, Page Down\n"
    "Shift + Return: a new line in Claude\nShift + Tab: Claude's modes\nLeft Alt + a key: the Alt key of a PC\n\nDrag with the mouse, then right Amiga + C: copy\nRight Amiga + V: paste\nRight Amiga + F: full screen, or a window\nLeft Amiga + M: to the next screen and back\n\nUses bebbossh by Stefan Franke (GPL 3)", (STRPTR)"OK" }; EasyRequestArgs(win, &e, NULL, NULL);
}
static void closewin(void) {
  int i; if (win) { curon = 0; ClearMenuStrip(win); CloseWindow(win); win = NULL; } if (menu) { FreeMenus(menu); menu = NULL; }
  if (scr) for (i = 0; i < NCOL; i++) if (got[i]) { ReleasePen(scr->ViewPort.ColorMap, mine[i]); got[i] = FALSE; }
  if (vi) { FreeVisualInfo(vi); vi = NULL; } if (own) { CloseScreen(own); own = NULL; } else if (scr) UnlockPubScreen(NULL, scr); scr = NULL;
}
static BOOL openwin(void) {
  static UWORD pens[] = { 0, 15, 15, 15, 8, 4, 15, 0, 11, 0, 7, 0, (UWORD)~0 }; int i; struct Screen *wb = LockPubScreen(NULL); if (!wb) return FALSE;
  if (full) { static ULONG col[28 * 3 + 2]; ULONG id = GetVPModeID(&wb->ViewPort); int d; col[0] = 16UL << 16; col[49] = 8UL << 16 | 20; for (i = 0; i < 48; i++) col[i + 1] = pal[i / 3][i % 3] * 0x01010101UL; for (i = 0; i < 24; i++) col[i + 50] = pal[18 + i / 3][i % 3] * 0x01010101UL; col[74] = 0;
    for (d = 5; d <= 8 && !own; d += 3)   /* 16-19 belong to the mouse pointer */
      own = OpenScreenTags(NULL, SA_DisplayID, id, SA_Width, wb->Width, SA_Height, wb->Height, SA_Depth, d, SA_Overscan, OSCAN_TEXT, SA_AutoScroll, TRUE, SA_Colors32, col, SA_Pens, pens, SA_Title, "Terminal", SA_ShowTitle, FALSE, SA_Font, &ta, TAG_DONE);
    if (!own) full = 0; else UnlockPubScreen(NULL, wb); }
  scr = own ? own : wb; if (!(vi = GetVisualInfo(scr, TAG_DONE))) return FALSE;
  for (i = 0; i < NCOL; i++) { if (own) { pen[i] = i == FG ? 15 : i == BG ? 0 : i > 17 ? i + 2 : i; continue; }
    mine[i] = pen[i] = ObtainBestPen(scr->ViewPort.ColorMap, pal[i][0] * 0x01010101UL, pal[i][1] * 0x01010101UL, pal[i][2] * 0x01010101UL, OBP_Precision, PRECISION_IMAGE, TAG_DONE); got[i] = pen[i] >= 0; if (!got[i]) pen[i] = i == 0 || (i >= BG && i < 25) ? 1 : 2; }
  if (!(menu = CreateMenus(nm, TAG_DONE)) || !LayoutMenus(menu, vi, GTMN_NewLookMenus, TRUE, TAG_DONE)) return FALSE;
  if (!own && (wx < 0 || ww < 200 || wh < 80)) { wx = 0; wy = scr->BarHeight + 1; ww = scr->Width; wh = scr->Height - wy; }
  win = own ? OpenWindowTags(NULL, WA_CustomScreen, own, WA_Left, 0, WA_Top, 0, WA_Width, own->Width, WA_Height, own->Height, WA_Borderless, TRUE, WA_Backdrop, TRUE, WA_SmartRefresh, TRUE, WA_NoCareRefresh, TRUE, WA_Activate, TRUE, WA_NewLookMenus, TRUE, WA_ReportMouse, TRUE, WA_IDCMP, IDCMP_RAWKEY | IDCMP_MENUPICK | IDCMP_MOUSEBUTTONS | IDCMP_MOUSEMOVE | IDCMP_ACTIVEWINDOW | IDCMP_INACTIVEWINDOW, TAG_DONE)
    : OpenWindowTags(NULL, WA_Title, "Terminal", WA_ScreenTitle, "Terminal", WA_Left, wx, WA_Top, wy, WA_Width, ww, WA_Height, wh, WA_MinWidth, 200, WA_MinHeight, 80, WA_MaxWidth, ~0, WA_MaxHeight, ~0, WA_PubScreen, scr, WA_AutoAdjust, TRUE, WA_CloseGadget, TRUE, WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_SizeGadget, TRUE, WA_SizeBBottom, TRUE, WA_SmartRefresh, TRUE, WA_NoCareRefresh, TRUE, WA_Activate, TRUE, WA_NewLookMenus, TRUE, WA_ReportMouse, TRUE,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_NEWSIZE | IDCMP_RAWKEY | IDCMP_MENUPICK | IDCMP_MOUSEBUTTONS | IDCMP_MOUSEMOVE | IDCMP_ACTIVEWINDOW | IDCMP_INACTIVEWINDOW, TAG_DONE);
  if (!win) return FALSE; SetMenuStrip(win, menu); measure(); return TRUE;
}
static void domenu(UWORD code) {
  int act = 0; while (code != MENUNULL) { struct MenuItem *it = ItemAddress(menu, code); act = (int)GTMENUITEM_USERDATA(it); code = it->NextSelect; }
  switch (act) { case 0: break; case M_NEW: if (state == RUN) say("Leave this computer first: type exit."); else again = 2; break; case M_FULL: saveprefs(); full = !full; closewin(); if (!openwin()) quit = 1; else saveprefs(); break; case M_ABOUT: help(); break; case M_QUIT: quit = 1; break; case M_COPY: copy(); break; case M_PASTE: paste(); break; case M_FONT: setfont(-1); break; default: setfont(act - M_SIZE); }
}
static void events(void) {
  struct IntuiMessage *m, k;
  while (win && (m = GT_GetIMsg(win->UserPort))) { k = *m; if (k.Class == IDCMP_RAWKEY) key(m); GT_ReplyIMsg(m);
    switch (k.Class) { case IDCMP_CLOSEWINDOW: quit = 1; break; case IDCMP_NEWSIZE: measure(); saveprefs(); break; case IDCMP_MENUPICK: domenu(k.Code); break; case IDCMP_MOUSEBUTTONS: case IDCMP_MOUSEMOVE: mouse(&k); break;
      case IDCMP_ACTIVEWINDOW: if (V.focus) reply("\033[I", 3); break; case IDCMP_INACTIVEWINDOW: if (V.focus) reply("\033[O", 3); break; } }
}

int main(int argc, char **argv) {
  int i, held = 0; BOOL ok = FALSE;
  me = (struct Process *)FindTask(NULL); V.reply = reply;
  GadToolsBase = OpenLibrary("gadtools.library", 39); DiskfontBase = OpenLibrary("diskfont.library", 36); AslBase = OpenLibrary("asl.library", 38); KeymapBase = OpenLibrary("keymap.library", 36); IFFParseBase = OpenLibrary("iffparse.library", 36);
  if (!GadToolsBase || !DiskfontBase || !KeymapBase) { say("Terminal needs Workbench 3.0 or newer."); goto end; }
  if (!(port = CreateMsgPort()) || (donesig = AllocSignal(-1)) < 0 || !(tp = CreateMsgPort()) || !(tr = (struct timerequest *)CreateIORequest(tp, sizeof *tr)) || OpenDevice("timer.device", UNIT_VBLANK, (struct IORequest *)tr, 0)) goto end;
  timer = TRUE; loadprefs(); if (!newfont(fontname, ta.ta_YSize) && !newfont("topaz.font", 8)) goto end;
  if (!openwin()) { say("The window could not be opened."); goto end; } ok = TRUE;
  if (argc > 1) { strncpy(place, argv[1], 190); for (i = 2; i < argc; i++) if (strlen(shcmd) + strlen(argv[i]) < 290) { if (i > 2) strcat(shcmd, " "); strcat(shcmd, argv[i]); } if (*shcmd) what = shcmd; else saveplaces(); start(); } else ask();
  while (!quit) { ULONG s;
    if (again) { i = again; again = 0; if (i == 1 && *place) start(); else ask(); }
    if (!V.hold || held > 3) { draw(); held = 0; }                   /* a picture that is only half there waits, but not for ever */
    if ((wc || V.hold) && !ticking) { tr->tr_node.io_Command = TR_ADDREQUEST; tr->tr_time.tv_secs = 0; tr->tr_time.tv_micro = 50000; SendIO((struct IORequest *)tr); ticking = TRUE; }
    s = Wait(1UL << port->mp_SigBit | 1UL << win->UserPort->mp_SigBit | 1UL << tp->mp_SigBit | 1UL << donesig | SIGBREAKF_CTRL_C);
    if (ticking && CheckIO((struct IORequest *)tr)) { WaitIO((struct IORequest *)tr); ticking = FALSE; if (V.hold) held++; if (wc && --wcticks <= 0) { struct DosPacket *p = wc; wc = NULL; ReplyPkt(p, DOSFALSE, 0); } }
    packets(); events(); if (s & 1UL << donesig) { packets(); ended(); } if (s & SIGBREAKF_CTRL_C) quit = 1;
  }
end:
  if (ok) saveprefs(); closewin();
  if (state == RUN) { dead = 1; give(); while (!(SetSignal(0, 0) & 1UL << donesig)) { if (client) Signal(client, SIGBREAKF_CTRL_C | SIGBREAKF_CTRL_F); packets(); give(); Delay(5); } }
  if (timer) { if (ticking) { AbortIO((struct IORequest *)tr); WaitIO((struct IORequest *)tr); } CloseDevice((struct IORequest *)tr); } if (tr) DeleteIORequest((struct IORequest *)tr); if (tp) DeleteMsgPort(tp); if (port) DeleteMsgPort(port); if (donesig >= 0) FreeSignal(donesig);
  if (font) { CloseFont(font); FreeMem(sdata, ssize); }
  if (IFFParseBase) CloseLibrary(IFFParseBase); if (KeymapBase) CloseLibrary(KeymapBase); if (AslBase) CloseLibrary(AslBase); if (DiskfontBase) CloseLibrary(DiskfontBase); if (GadToolsBase) CloseLibrary(GadToolsBase);
  return 0;
}
