/* SoundCheck: finds out what makes a sound buzz.  It uses Galaxian's own sound and
   drawing in numbered steps, compares the machine's speed with the real clock, and
   writes what it measured to PROGDIR:SoundCheck.txt.  Esc stops it. */
#define main galaxian_main
#include "../galaxian/galaxian.c"
#undef main
enum { SILENT, NOTE, HUM, OLDHUM, LASER };
static const struct { const char *name; BYTE sound, moving, quick, awake; } step[] = {
    { "NOTE, STILL PICTURE", NOTE, 0, 1, 1 },
    { "NOTE, GAME: NEW DRAWING, AWAKE", NOTE, 1, 1, 1 },
    { "NOTE, GAME: NEW DRAWING, SLEEPING", NOTE, 1, 1, 0 },
    { "NOTE, GAME: OLD DRAWING, AWAKE", NOTE, 1, 0, 1 },
    { "LASER, GAME: NEW DRAWING, AWAKE", LASER, 1, 1, 1 },
    { "NO SOUND, STILL PICTURE", SILENT, 0, 1, 1 },
};
#define STEPS (sizeof step / sizeof step[0])
#ifndef SECONDS
#define SECONDS 7
#endif
static char report[2000];
static int used;
static ULONG clocktime(void) { return BattClockBase ? ReadBattClock() : 0; }
static void note(const char *line) { while (*line && used < 1998) report[used++] = *line++; }
static void save(void)
{
    BPTR f = Open((STRPTR)"PROGDIR:SoundCheck.txt", MODE_NEWFILE);
    if (!f) return;
    Write(f, report, used);
    Close(f);
}
static void both(int x, int y, int pen, const char *s)      /* on both screens */
{
    struct Buf *keep = b;
    b = &buf[0]; text(x, y, pen, s);
    b = &buf[1]; text(x, y, pen, s);
    b = keep;
}
static void moving_picture(const char *label)   /* the game, with the step number where it says DEMO */
{
    int which = hidden, words = buf[hidden].hud || buf[hidden].wipe;
    draw(0);
    if (words) { b = &buf[which]; text(-1, 247, YELLOW, label); }
}
static void clear(void) { SetRast(&buf[0].rp, 0); SetRast(&buf[1].rp, 0); buf[0].n = buf[1].n = 0; }
static void steady(int hz, int vol, int steps)
{
    if (!sound_ok) return;
    if (hum != steps) { tone(100, 0); start(3, waves + 256 - 2 * steps, steps, chipclock / steps / hz, vol, 0); hum = steps; }
    ctl->ioa_Period = chipclock / steps / hz;
    ctl->ioa_Volume = vol;
    control(ADCMD_PERVOL, ADIOF_PERVOL);
}
static BOOL stop_key(void)
{
    struct IntuiMessage *msg;
    BOOL stop = FALSE;
    while ((msg = (struct IntuiMessage *)GetMsg(win->UserPort)) != NULL) {
        if (msg->Code == 0x45) stop = TRUE;
        ReplyMsg((struct Message *)msg);
    }
    return stop;
}

int main(void)
{
    char s[120];
    ULONG v, c;
    int i;
    BattClockBase = OpenResource((STRPTR)BATTCLOCKNAME);
    if (GfxBase->LibNode.lib_Version < 39 || !open_screen()) { close_screen(); return 20; }
    v = VB; c = clocktime();
    open_all_sound();
    format(s, "sound opened: %ld   making the sounds: %ld/50 s, real clock %ld s   Galaxian would draw with the %s\n", (LONG)sound_ok,
           (LONG)(VB - v), (LONG)(clocktime() - c), quick ? "processor" : "blitter");
    note(s);
    for (i = 0; i < STARS; i++) { stars[i].x = rnd(W); stars[i].y = rnd(H * 16); stars[i].colour = 1 + rnd(3); stars[i].speed = 9; }

    for (i = 0; i < STEPS; i++) {
        ULONG begin, last, sec, now, firstsec = 0, firstvb = 0, lastsec = 0, lastvb = 0;
        int pictures_drawn = 0, late = 0, worst = 0, n = 0;
        clear(); hush(0); tone(100, 0);
        quick = step[i].quick; awake = step[i].awake;
        if (step[i].moving) {
            int l, r, f;
            seed = 0x2468ace1; level = 1; new_game(TRUE); demo = 1;
            for (n = 0; n < 60; n++) { robot(&l, &r, &f); update(l, r, f); }
            n = 0;
        }
        format(s, step[i].moving ? "        STEP %ld OF %ld         " : "STEP %ld OF %ld", (LONG)i + 1, (LONG)STEPS);
        if (!step[i].moving) both(108, 100, YELLOW, s);
        if (!step[i].moving) both((W - 8 * strlen(step[i].name)) / 2, 124, WHITE, step[i].name);
        begin = last = VB; sec = clocktime();
        while (VB - begin < SECONDS * 50) {
            ULONG ticks;
            int l, r, f;
            next_picture(last);
            ticks = VB - last; last += ticks;
            if (ticks > 1) late++;
            if (ticks > worst) worst = ticks;
            if ((now = clocktime()) != sec) {           /* the real clock just moved on a second */
                sec = now;
                if (!firstsec) { firstsec = now; firstvb = VB; }
                lastsec = now; lastvb = VB;
            }
            if (step[i].moving) {
                robot(&l, &r, &f); update(l, r, f); moving_picture(s);
                if (state != PLAY) { level = 1; new_game(TRUE); demo = 1; }
            }
            pictures_drawn++; n++;
            if (n & 1) switch (step[i].sound) {
            case NOTE:   steady(440, 30, 64); break;
            case HUM:    steady(120 + iabs((n & 127) - 64), 30, 128); break;
            case OLDHUM: steady(120 + iabs((n & 127) - 64), 30, 32); break;
            }
            if (step[i].sound == LASER && n % 30 == 1) start(0, samples[S_SHOOT], slen[S_SHOOT], chipclock / RATE, 40, 1);
            if (stop_key()) { i = STEPS; break; }
        }
        if (i == STEPS) break;
        tone(100, 0); hush(0);
        format(s, "%ld %s: %ld pictures, late %ld, worst %ld; real clock: %ld screens in %ld s\n", (LONG)i + 1, step[i].name,
               (LONG)pictures_drawn, (LONG)late, (LONG)worst, (LONG)(lastvb - firstvb), (LONG)(lastsec - firstsec));
        note(s);
        save();                                         /* now, in case it is stopped early */
        clear();
        for (n = 0; n < 40; n++) next_picture(VB);             /* a short quiet gap between steps */
    }
    sound_close();
    save();
    clear();
    both(116, 100, YELLOW, "ALL DONE");
    both(44, 124, WHITE, "WHICH STEP NUMBERS BUZZED?");
    for (i = 0; i < 400 && !stop_key(); i++) WaitTOF();
    close_screen();
    return 0;
}
