/* The terminal's screen against known answers, and against rubbish. make test */
#include "vt.h"
static char ans[4096]; static int na, fails;
static void rep(const char *s, int n) { if (na + n < 4096) { memcpy(ans + na, s, n); na += n; } ans[na] = 0; }
static void w(const char *s) { vt((const u8 *)s, strlen(s)); }
static const char *line(int y) { static char b[MAXC * 4]; int x, n = 0, e = 0; for (x = 0; x < V.cols; x++) { u16 c = V.row[y]->c[x].ch; if (!c) continue; if (c < 128) b[n++] = c; else if (c < 0x800) { b[n++] = 0xc0 | c >> 6; b[n++] = 0x80 | (c & 63); } else { b[n++] = 0xe0 | c >> 12; b[n++] = 0x80 | (c >> 6 & 63); b[n++] = 0x80 | (c & 63); } if (c != ' ') e = n; } b[e] = 0; return b; }
static void is(int y, const char *want) { if (strcmp(line(y), want)) { printf("FAIL row %d: \"%s\" and not \"%s\"\n", y, line(y), want); fails++; } }
static void ok(int c, const char *n) { if (!c) { printf("FAIL %s\n", n); fails++; } }
static void fresh(void) { w("\033c"); na = 0; }
int main(int n, char **v) {
  int i, y; V.reply = rep; vtsize(20, 6);
  if (n > 1) { FILE *f = fopen(v[1], "rb"); u8 b[777]; int k; if (n > 3) vtsize(atoi(v[2]), atoi(v[3])); while ((k = fread(b, 1, sizeof b, f)) > 0) vt(b, k); fclose(f); for (y = 0; y < V.rows; y++) puts(line(y)); return 0; }
  w("hello\r\nworld"); is(0, "hello"); is(1, "world"); ok(V.x == 5 && V.y == 1, "place");
  fresh(); w("12345678901234567890"); ok(V.y == 0 && V.wrap, "last column waits"); w("X"); is(1, "X"); fresh(); w("12345678901234567890\r\nX"); is(1, "X"); is(2, "");
  fresh(); w("1\r\n2\r\n3\r\n4\r\n5\r\n6\r\n7"); is(0, "2"); is(5, "7"); ok(V.nback == 1 && V.back[0]->c[0].ch == '1', "scroll back");
  fresh(); w("1\r\n2\r\n3\r\n4\r\n5\r\n6\033[2;4r\033[4;1H\n"); is(0, "1"); is(1, "3"); is(2, "4"); is(3, ""); is(4, "5"); w("\033[2;1H\033M"); is(1, ""); is(2, "3"); is(4, "5");
  fresh(); w("a\r\nb\r\nc\033[1;1H\033[L"); is(0, ""); is(1, "a"); w("\033[2M"); is(0, "b"); is(1, "c"); fresh(); w("abcdef\033[1;3H\033[2P"); is(0, "abef"); w("\033[2@"); is(0, "ab  ef"); w("\033[1X\033[K"); is(0, "ab");
  fresh(); w("\xe2\x95\xad\xe2\x94\x80\xe2\x95\xae \xe2\x9d\xaf \xc3\xa9"); is(0, "\xe2\x95\xad\xe2\x94\x80\xe2\x95\xae \xe2\x9d\xaf \xc3\xa9"); ok(V.x == 7, "UTF-8 widths");
  fresh(); for (i = 0; i < 3; i++) { u8 b = "\xe2\x94\x80"[i]; vt(&b, 1); } is(0, "\xe2\x94\x80"); fresh(); w("\xf0\x9f\x98\x80x"); ok(V.x == 3 && V.row[0]->c[1].ch == 0, "wide"); w("\033[1;2Hy"); ok(V.row[0]->c[0].ch == ' ' && V.row[0]->c[1].ch == 'y', "half of a wide one"); w("\033[1;1H\xe2\x9c\x94\xef\xb8\x8f."); ok(V.x == 2, "no width");
  fresh(); w("one\033[?1049h\033[Htwo"); is(0, "two"); w("\033[?1049l"); is(0, "one"); ok(V.x == 3, "back again"); fresh(); w("\033(0lqk\033(B x"); is(0, "\xe2\x94\x8c\xe2\x94\x80\xe2\x94\x90 x");
  fresh(); w("\033[1;31;44mA\033[0mB\033[38;5;208mC\033[38;2;215;119;87mD\033[48;2;55;55;55mE\033[7mF\033[38:2:255:255:255mG"); { Cell *c = V.row[0]->c; ok(c[0].fg == 1 && c[0].bg == 4 && c[0].at == BOLD, "colours"); ok(c[1].fg == FG && c[1].bg == BG && !c[1].at, "normal"); ok(c[2].fg != FG && c[3].fg != FG && c[3].fg != 0, "many colours"); ok(c[4].bg == 18, "dark"); ok(c[3].fg == 25, "orange"); ok(nearest(34, 92, 43, 1) == 20 && nearest(122, 41, 54, 1) == 19 && nearest(0, 0, 0, 1) == 0, "shades of changes"); ok(c[5].at & REV, "reverse"); ok(c[6].fg == 15, "colons"); }
  fresh(); w("ab\033[6n\033[c\033[?2026$p\033]11;?\007\033[18t"); ok(!strcmp(ans, "\033[1;3R\033[?62;22c\033[?2026;2$y\033]11;rgb:0000/0000/0000\033\\\033[8;6;20t"), "answers");
  fresh(); w("\033]0;My title\007x\033]2;Other\033\\y"); is(0, "xy"); ok(!strcmp(V.title, "Other"), "title"); w("\033P+q544e\033\\z\033_abc\033\\"); is(0, "xyz"); w("\033[>4;2m\033[<u\033[?u\033[>1u!"); is(0, "xyz!"); ok(!V.pen.at, "unknown ones do nothing");
  fresh(); w("1\r\n2\r\n3\r\n4\r\n5\r\n6"); vtsize(30, 4); is(3, "6"); is(0, "3"); vtsize(12, 8); is(3, "6"); is(7, ""); w("\033[8;1Hend"); is(7, "end");
  /* what has to be drawn: a window that only follows the dirty marks and the scrolling must look the same */
  { static u16 win[MAXR][MAXC], t[MAXC]; int step, x; vtsize(40, 12); fresh(); srand(4); for (y = 0; y < 12; y++) for (x = 0; x < 40; x++) win[y][x] = ' '; alldirty();
    for (step = 0; step < 60000; step++) { char b[64]; switch (rand() % 14) { case 0: sprintf(b, "\033[%d;%dH", rand() % 14, rand() % 44); break; case 1: strcpy(b, "\n\n"); break; case 2: sprintf(b, "\033[%d;%dr", 1 + rand() % 6, 7 + rand() % 7); break; case 3: sprintf(b, "\033[%dL", rand() % 5); break; case 4: sprintf(b, "\033[%dM", rand() % 5); break; case 5: strcpy(b, "\033M"); break; case 6: sprintf(b, "\033[%dJ", rand() % 3); break; case 7: sprintf(b, "\033[%dP\033[%d@", rand() % 9, rand() % 9); break; case 8: strcpy(b, "\xf0\x9f\x98\x80"); break; case 9: strcpy(b, rand() % 2 ? "\033[?1049h" : "\033[?1049l"); break; case 10: sprintf(b, "\033[%d%c", rand() % 15, "ST"[rand() % 2]); break; default: sprintf(b, "text%d", rand()); }
      w(b); if (rand() % 3) continue;
      if (V.pend) { int k = V.pend, a = V.ptop, z = V.pbot; for (; k > 0; k--) { memcpy(t, win[a], sizeof t); for (y = a; y < z; y++) memcpy(win[y], win[y + 1], sizeof t); } for (; k < 0; k++) for (y = z; y > a; y--) memcpy(win[y], win[y - 1], sizeof t); V.pend = 0; }
      for (y = 0; y < 12; y++) { for (x = V.d0[y]; x <= V.d1[y]; x++) win[y][x] = V.row[y]->c[x].ch; clean(y); }
      for (y = 0; y < 12; y++) for (x = 0; x < 40; x++) if (win[y][x] != V.row[y]->c[x].ch) { printf("FAIL drawing, step %d row %d\n", step, y); return 1; } } }
  srand(3); for (i = 0; i < 3000000; i++) { static const char S[] = "\033\033[[[;;?0123456789HJKLMPSTXrmhl@ABCDbdfsu\n\n\r\t]P\\\007 xyz\xe2\x94\x80\xf0\x9f"; u8 b = rand() % 8 ? S[rand() % (sizeof S - 1)] : rand(); vt(&b, 1); if (i % 5000 == 0) vtsize(10 + rand() % 200, 3 + rand() % 98); if (V.x < 0 || V.x >= V.cols || V.y < 0 || V.y >= V.rows || V.top > V.bot || V.bot >= V.rows) { puts("FAIL out of the screen"); return 1; } na = 0; }
  printf("%d failed\n", fails); return fails;
}
