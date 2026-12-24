// Every press gets an answer, and the right one: core/answer.c. Presses every key of every page in many ways and compares what
// the song did with what the lights and the words say.
//   gcc -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined core/*.c tests/test_answers.c -lm -o /tmp/test_answers && /tmp/test_answers
#include "../core/agar.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int bad, limit = 40;
static const char *page_ = "", *how_ = "";
static int key_ = -1;
#define CHECK(x) do { if (!(x)) { bad++; if (bad < limit) printf("line %d: %s   [%s, %s, key %d.%d] %d \"%s\" \"%s\"\n", __LINE__, #x, page_, how_, key_ / 16 + 1, key_ % 16 + 1, b.h.kind, b.h.what, b.h.where); } } while (0)

enum { VAL = 64, PAR = 80, TRK = 96, CTL = 112, MUTE = 116, CLEAR = 117, CTRL = 118, UNDO = 121, EUC = 122, BIB = 123, PET = 124 };
static agar_core *c, *kept, *start;
typedef struct { agar_song s; agar_head h; agar_cell k[AGAR_KEYS]; bool touched, changed[AGAR_KEYS], red[AGAR_KEYS], address[AGAR_KEYS]; int lit, pads; } seen;
static seen a, b;
static void emit(void *x, uint32_t f, int cable, const uint8_t d[3]) { (void)x; (void)f; (void)cable; (void)d; }
static void run(double t) { int block = t > .4 ? 2048 : 256; for (int i = 0; i < t * 48000 / block; i++) agar_render(c, (uint32_t)block, 48000, 120, 0, false, emit, 0); }
static void down(int k) { agar_key(&c->from_link, k, true); run(.006); }
static void up(int k) { agar_key(&c->from_link, k, false); run(.006); }
static void tap(int k) { down(k); up(k); }
static void hold(int k) { down(k); run(.4); up(k); }
static void look(seen *l, int key) {
    memset(l, 0, sizeof *l);
    c->dirty = true;
    memcpy(&l->s, &c->song, sizeof l->s);
    agar_headline(c, &l->s, &l->h);
    uint32_t now = atomic_load(&c->now_ms);
    for (int k = 0; k < AGAR_KEYS; k++) {
        uint32_t at = atomic_load(&c->flash_ms[k]);
        int how = at && now - at < 470 ? atomic_load(&c->flash[k]) >> 8 : 0;
        l->changed[k] = how == 1; l->red[k] = how == 2; l->address[k] = how == 3;
        l->lit += how == 1 || how == 3;
    }
    if (key >= 0) { uint32_t at = atomic_load(&c->touched_ms[key]); l->touched = at && now - at < 470; }
    l->pads = atomic_load(&c->pads);
}

static bool changed(void) { return memcmp(&a.s.p, &b.s.p, sizeof a.s.p) || a.s.sheet != b.s.sheet || memcmp(a.s.full, b.s.full, sizeof a.s.full); }
static bool moved(void) {
    return a.s.view != b.s.view || (b.s.view == AV_PAGE && a.s.par != b.s.par) || a.s.learn.mode != b.s.learn.mode || a.s.learn.item != b.s.learn.item || a.s.learn.kind != b.s.learn.kind || a.s.help != b.s.help || a.s.cur != b.s.cur || a.s.cycle != b.s.cycle;
}
static bool set(void) {  // something else that stays: when patterns change, the count-in, the pads
    return a.s.wait != b.s.wait || a.s.count_in != b.s.count_in || a.s.click != b.s.click || a.pads != b.pads || a.s.learn.level != b.s.learn.level || a.s.learn.staff != b.s.learn.staff || a.s.learn.task != b.s.learn.task || a.s.learn.day != b.s.learn.day;
}

static bool plays(void) { const agar_learn *l = &a.s.learn; return a.s.view == AV_KEYS && (!l->mode || !agar_no_note(l, key_)); }  // the keys of rows 1 to 6 are notes

static void judge(void) {
    bool answered = b.s.answer.number != a.s.answer.number;
    int kind = answered ? b.s.answer.kind : AGAR_NO_ANSWER;
    CHECK(b.touched || (plays() && key_ < TRK));  // keys that play are white while they are held
    CHECK(b.s.answer.number - a.s.answer.number < 3);
    if (changed() && !moved() && b.s.view != AV_NOTE) CHECK(kind == AGAR_CHANGED && b.lit);
    if (changed() && b.s.view != AV_NOTE) CHECK(kind != AGAR_ALREADY && kind != AGAR_CANT);
    if (kind == AGAR_CHANGED) CHECK(changed() || set());
    if (kind == AGAR_ALREADY || kind == AGAR_CANT) CHECK(!changed());
    CHECK(b.red[key_] == (kind == AGAR_CANT));
    if (kind == AGAR_CANT || kind == AGAR_ALREADY) CHECK(!b.lit);
    if (moved() && a.s.view != b.s.view) { int many = 0; for (int k = 0; k < 80; k++) many += b.changed[k]; CHECK(!many); }  // a page opens without a blink
    if (kind) {
        CHECK(b.h.kind == kind && b.h.what[0] && strlen(b.h.what) < 72 && strlen(b.h.where) < 118);
        CHECK(!strstr(b.h.what, "  ") && !strstr(b.h.where, "  ") && !strstr(b.h.where, "..") && !strstr(b.h.what, "is is") && b.h.where[0] != '.');
        CHECK(b.h.hue >= 0 && b.h.hue < 16);
        const char *arrow = strstr(b.h.what, " \xE2\x86\x92 ");
        if (arrow) { size_t n = strlen(arrow + 5); CHECK(kind == AGAR_CHANGED && n); if (arrow[5] >= '0' && arrow[5] <= '9') CHECK(strncmp(arrow - n, arrow + 5, n) || arrow[-(int)n - 1] != ' '); }  // what it was is not what it is
        if (kind != AGAR_CHANGED) CHECK(!strstr(b.h.what, "reset") && !strstr(b.h.what, "cleared"));
    }
    // A key that did nothing at all says so.
    if (!a.k[key_].color && !changed() && !moved() && !set() && a.s.latch == b.s.latch && c->live_note[key_] < 0 && !plays() && !b.s.help && !memcmp(&a.s.note, &b.s.note, sizeof a.s.note)) CHECK(kind);
    // Half a second later the lights are what they are.
    run(.5);
    agar_cell now[AGAR_KEYS];
    c->dirty = true; run(.006);
    agar_look(c, &b.s);
    agar_show(c, &b.s, now);
    if (!b.s.copy && !b.s.temp) for (int k = 0; k < AGAR_KEYS; k++) if (now[k].color != now[k].calm) { CHECK(!"it goes on flashing"); break; }
}

static void page(const char *name) {
    static const char *const HOW[] = {"tap", "hold", "clear", "ctrl", "copy", "mute", "again"};
    run(1.1);
    page_ = name;
    memcpy(start, c, sizeof *c);
    for (int key = 0; key < AGAR_KEYS; key++) for (int how = 0; how < 7; how++) {
        memcpy(c, start, sizeof *c);
        key_ = key; how_ = HOW[how];
        if (key >= CTL && how) continue;
        if (how == 2 || how == 4) tap(CLEAR);
        if (how == 3 || how == 4) tap(CTRL);
        if (how == 5) tap(MUTE);
        if (how == 6) tap(key);
        if (how == 6 && key >= PAR) continue;
        run(1.1);
        agar_look(c, &a.s); look(&a, key); agar_view(c, &a.s, a.k);
        down(key);
        if (how == 1) run(.35);
        up(key);
        look(&b, key);
        judge();
    }
    memcpy(c, start, sizeof *c);
}

static void answer(const char *what, const char *where, int kind) {
    b.s.answer.number = 0; look(&b, -1);
    CHECK(b.h.kind == kind && !strcmp(b.h.what, what) && (!where || !strcmp(b.h.where, where)));
}
static void back(void) { memcpy(c, kept, sizeof *c); run(.02); key_ = 0; how_ = "by hand"; }

int main(int argc, char **argv) {
    static const char *const P[16] = {"Steps", "Pulses", "Division", "Cycles", "Repeats", "Time", "Voicing", "Range", "Velocity", "Sustain", "Random", "Timing", "Pitch", "Scale", "Channel", "When"};
    static char text[1 << 18];
    if (argc > 1) limit = atoi(argv[1]);
    FILE *f = fopen("tests/song.txt", "r");
    if (!f) { printf("no song\n"); return 1; }
    int n = (int)fread(text, 1, sizeof text, f);
    fclose(f);
    c = malloc(sizeof *c); kept = malloc(sizeof *c); start = malloc(sizeof *c);
    agar_init(c);
    atomic_store(&c->plays, 1); atomic_store(&c->pads, 1);
    if (!agar_restore(c, text, n)) { printf("bad song\n"); return 1; }
    atomic_store(&c->running, 0); run(.2);
    memcpy(kept, c, sizeof *c);

    page("Euclid");
    for (int i = 0; i < 16; i++) { back(); tap(PAR + i); page(P[i]); }
    for (int i = 0; i < 16; i += 4) { back(); hold(PAR + i); if (c->song.view == AV_MIX) page("All tracks, one parameter"); }
    back(); hold(PAR + 9); page("Sustain, all");
    back(); tap(EUC); page("All tracks");
    back(); tap(BIB); page("Biblion");
    back(); tap(CTL + 2); page("Patterns");
    back(); tap(CTL + 8); page("Tempo");
    back(); tap(CTL + 7); page("Length");
    back(); tap(TRK + 7); page("Sound");
    back(); tap(CTRL); tap(0); tap(CTRL); page("Step picked");
    back(); hold(0); page("Note menu");
    back(); tap(PET); page("Petri");
    back(); hold(PET); page("The map");
    static const struct { int mode, item, level; const char *name; } LEARN[] = {{LEARN_LIST, LIST_PAGES + ABOUT_RHYTHM, 0, "Pages of rhythm"}, {LEARN_LIST, LIST_CHORDS, 0, "Chords to follow"}, {LEARN_HEAR, ABOUT_INTERVALS, 5, "Hear intervals"},
        {LEARN_HEAR, ABOUT_CHORDS, 1, "Hear chords"}, {LEARN_HEAR, ABOUT_RHYTHM, 3, "Hear rhythms"}, {LEARN_HEAR, ABOUT_NOTES, 3, "Hear notes"}, {LEARN_HEAR, ABOUT_KEYS, 3, "Hear home"}, {LEARN_FIND, 6, 0, "Praxis"}, {LEARN_PAGE, 3, 0, "A theory page"},
        {LEARN_NAME, ABOUT_NOTES, 5, "Name notes"}, {LEARN_NAME, ABOUT_CHORDS, 7, "Name chords"}, {LEARN_NAME, ABOUT_KEYS, 2, "Name keys"}, {LEARN_NAME, ABOUT_RHYTHM, 3, "Name rhythms"},
        {LEARN_BUILD, ABOUT_CHORDS, 3, "Build chords"}, {LEARN_BUILD, ABOUT_SCALES, 1, "Build scales"}, {LEARN_BUILD, ABOUT_RHYTHM, 1, "Build rhythms"},
        {LEARN_GAME, ABOUT_NOTES, 1, "Catch"}, {LEARN_GAME, ABOUT_INTERVALS, 1, "Closest"}, {LEARN_GAME, ABOUT_CHORDS, 3, "Pairs"}, {LEARN_GAME, ABOUT_RHYTHM, 1, "Tap it back"}, {LEARN_GAME, ABOUT_PROGRESSIONS, 1, "Land on it"},
        {LEARN_SEEK, ABOUT_SOLOS, 1, "Praxis, solos"}, {LEARN_SEEK, ABOUT_RHYTHM, 1, "Praxis, rhythm"}, {LEARN_LIST, LIST_FADE, 0, "Ways to fade"}, {LEARN_PAGE, 60, 0, "A page with a staff"},
        {LEARN_LIST, LIST_TRAIN, 0, "Train"}, {LEARN_RACE, 0, 0, "A race"}, {LEARN_DAY, 16, 0, "A day, by ear"}, {LEARN_DAY, 0, 0, "A day, a page"}};
    for (int i = 0; i < (int)(sizeof LEARN / sizeof *LEARN); i++) { back(); agar_do(&c->from_screen, AGAR_DO_LEARN, AGAR_OPEN(LEARN[i].mode, LEARN[i].item)); run(.01); if (LEARN[i].level > 1) tap(79 + LEARN[i].level); page(LEARN[i].name); }

    // The words, one by one.
    page_ = "words";
#define TO " \xE2\x86\x92 "
    back(); tap(PAR + 8); tap(VAL + 15); answer("Velocity 87" TO "127", "Track 5", AGAR_CHANGED); run(1); tap(VAL + 15); answer("Velocity is already 127", "Track 5", AGAR_ALREADY);
    tap(UNDO); answer("Undone: Velocity 127" TO "87", "Track 5. Nothing more to undo", AGAR_CHANGED); tap(UNDO); answer("Nothing to undo", NULL, AGAR_CANT);
    run(3.2); look(&b, -1); CHECK(!b.h.kind && !strncmp(b.h.what, "Velocity", 8));  // the card is gone, the page's name is back
    back(); tap(PAR + 8); tap(PAR + 13); look(&b, -1); CHECK(!b.h.kind && !strncmp(b.h.what, "Scale", 5));
    // A knob is one change, however long it turns, and Undo knows all of it.
    back(); run(1); agar_turn(&c->from_screen, AP_VELOCITY, AGAR_KNOB_START, 0);
    for (int v = 88; v <= 110; v++) { agar_turn(&c->from_screen, AP_VELOCITY, AGAR_KNOB_TURN, v); run(.02); look(&b, -1); CHECK(b.lit == 0); }
    agar_turn(&c->from_screen, AP_VELOCITY, AGAR_KNOB_END, 0); run(.02); answer("Velocity 87" TO "110", "Track 5", AGAR_CHANGED); CHECK(b.lit);
    tap(UNDO); answer("Undone: Velocity 110" TO "87", NULL, AGAR_CHANGED);
    // Out of sight: the parameter in row 6 and the track in row 7.
    back(); tap(PAR + 8); tap(VAL + 15); tap(PAR + 13); run(1.1); tap(UNDO); look(&b, -1); CHECK(b.address[PAR + 8] && b.address[TRK + 4] && b.lit == 2);
    back(); tap(CTRL); tap(CLEAR); tap(TRK + 4); look(&b, -1); CHECK(b.h.kind == AGAR_WAITS);
    { agar_cell v[AGAR_KEYS]; bool dark = false, lit = false; for (int i = 0; i < 20; i++) { run(.05); agar_look(c, &b.s); agar_show(c, &b.s, v); if (v[TRK + 4].color == 7) lit = true; else dark = true; } CHECK(lit && dark); }  // what Copy holds blinks
    run(4); look(&b, -1); CHECK(b.h.kind == AGAR_WAITS); tap(TRK + 1); look(&b, -1); CHECK(b.h.kind == AGAR_CHANGED && b.address[TRK + 1]);
    // A pattern that waits, and then comes in.
    back(); tap(CTL); run(.3); tap(CTL + 2); tap(2); answer("Next: pattern 3", NULL, AGAR_WAITS); run(2.6); look(&b, -1); CHECK(b.h.kind == AGAR_CHANGED && strstr(b.h.what, "attern 3"));
    // Temp: what goes back answers once more.
    back(); tap(PAR + 8); tap(CTL + 3); run(1.1); tap(VAL + 15); run(1.1); tap(CTL + 3); look(&b, -1); CHECK(b.h.kind == AGAR_CHANGED && b.lit);
    // What flashed on one page doesn't go on in the next one: the keys have their own colors there at once.
    page_ = "another page"; for (int to = 0; to < 6; to++) for (int wait = 1; wait < 40; wait += 6) {
        back(); tap(PET); if (to > 3) { tap(EUC); tap(PAR + 13); } run(1.2); if (to > 3) tap(16 + 2); else { agar_do(&c->from_screen, AGAR_DO_ROOT, 2); agar_do(&c->from_screen, AGAR_DO_SCALE, 1); } run(wait * .01);
        if (to == 5) tap(PET); else if (to == 4) tap(PAR + 12); else agar_do(&c->from_screen, AGAR_DO_LEARN, (int[]){AGAR_OPEN(LEARN_LIST, LIST_MAP), AGAR_OPEN(LEARN_LIST, LIST_TRAIN), AGAR_OPEN(LEARN_NAME, ABOUT_CHORDS), AGAR_OPEN(LEARN_FIND, 0)}[to]);
        for (int i = 0; i < 30; i++) { run(.02); agar_cell v[AGAR_KEYS], u[AGAR_KEYS]; agar_look(c, &b.s); agar_show(c, &b.s, v); agar_view(c, &b.s, u); for (int k = 0; k < 80; k++) { if (atomic_load(&c->touched_ms[k])) continue; key_ = k; CHECK(v[k].color == u[k].color); } }
    }
    // The music is no answer: nothing flashes by itself.
    back(); tap(CTL); run(1.2); for (int i = 0; i < 300; i++) { run(.02); look(&b, -1); CHECK(!b.lit && !b.h.kind); }

    // However fast somebody plays, no key flashes more than three times in a second.
    page_ = "too fast";
    static const int FAST[] = {75, VAL + 15, 3, UNDO, TRK + 3, PAR + 8, TRK + 15, CTL + 3};
    for (int q = 0; q < 8; q++) for (int hz = 4; hz <= 16; hz += 4) {
        back(); tap(PAR + (q == 0 ? 6 : 8)); run(1.1);
        key_ = FAST[q];
        static uint32_t at[4096];
        int count = 0, most = 0;
        bool white = false;
        for (int i = 0; i < 3 * 100; i++) {
            if (i % (100 / hz) == 0) agar_key(&c->from_link, key_, true);
            if (i % (100 / hz) == 100 / hz / 2) agar_key(&c->from_link, key_, false);
            run(.01);
            agar_cell v[AGAR_KEYS];
            agar_look(c, &b.s); agar_show(c, &b.s, v);
            bool now = v[key_].color != v[key_].calm;
            if (now && !white) at[count++] = atomic_load(&c->now_ms);
            white = now;
        }
        for (int i = 0; i < count; i++) { int in = 0; for (int j = i; j < count; j++) in += at[j] - at[i] < 1000; if (in > most) most = in; }
        CHECK(most <= 3 && count);
    }
    printf(bad ? "answers: %d checks FAILED\n" : "answers: all checks pass\n", bad);
    return bad > 0;
}
