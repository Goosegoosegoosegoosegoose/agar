// Train: every day of every course from the first part to the last, Today over many days, races, and leaving in the middle.
//   gcc -std=gnu11 -O1 -g -Wall -Wextra -fsanitize=address,undefined core/*.c tests/test_train.c -lm -o /tmp/test_train && /tmp/test_train
#include "../core/practice.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static agar_core *c;
static double now_;
static int sounds;
static void emit(void *x, uint32_t f, int cable, const uint8_t b[3]) { (void)x; (void)f; if (!cable && (b[0] & 0xF0) == 0x90) sounds++; }
#define S (&c->song)
#define L (&c->song.learn)
#define P (&c->practice)
#define M (&c->practice.memory)
static const char *asks(void) { static agar_words w; agar_practice_words(S, &w); return w.ask; }
static const char *tells(void) { static agar_words w; agar_practice_words(S, &w); return w.tell; }
static const char *facts(void) { static agar_words w; agar_practice_words(S, &w); return w.facts; }
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("line %d: %s   [day %d, part %d of %d, turn %d, mode %d kind %d level %d | %s | %s | %s]\n", __LINE__, #__VA_ARGS__, L->day, L->task + 1, L->tasks, L->turns, L->mode, L->kind, L->level, asks(), tells(), facts()); exit(1); } } while (0)
enum { NEXT = 114, SHOW = 120, PETRI = 124, EUCLID = 122 };
static void block(int frames) { agar_render(c, (uint32_t)frames, 48000, 120, 0, false, emit, NULL); now_ += frames / 48000.; }
static void seconds(double t) { for (double end = now_ + t; now_ < end;) block(256); }
static void key(int k, int down) { agar_key(&c->from_link, k, down); block(64); }
static void tap(int k) { key(k, 1); block(256); key(k, 0); }
static void hold(int k) { key(k, 1); seconds(.5); key(k, 0); }
static void open_(int what, int item) { agar_do(&c->from_screen, AGAR_DO_LEARN, AGAR_OPEN(what, item)); block(64); }
static void reset(void) { agar_free(c); agar_init(c); now_ = 0; block(64); }
static agar_cell seen[128]; static agar_song copy;
static void look(void) { c->dirty = true; block(64); agar_look(c, &copy); agar_show(c, &copy, seen); }
static int note_at(int k) { return 30 + 5 * (7 - k / 16) + k % 16; }
static int key_of(int pc, int rows) { for (;;) { int k = rand() % (rows * 16); if (note_at(k) % 12 == pc) return k; } }

static bool four_rows(void) {  // rhythms to choose from: none is empty, no two are the same
    if (L->kind != ABOUT_RHYTHM || (L->mode != LEARN_NAME && L->mode != LEARN_HEAR)) return true;
    for (int i = 0; i < 4; i++) { if (!L->row[i]) return false; for (int k = 0; k < i; k++) if (L->row[i] == L->row[k]) return false; }
    return true;
}

static bool answer(void) {  // the question that is open, right at once. false: only Next goes on from here
    CHECK(four_rows());
    if (L->turn == TURN_RIGHT || L->between) return false;
    if (L->mode == LEARN_FIND) {
        int pc = agar_pitch_class(L->wanted), rows = L->race ? 5 : 6;
        if (L->ask == ASK_EVERY) { for (int k = 0; k < 96; k++) if (note_at(k) % 12 == pc) tap(k); } else tap(key_of(pc, rows));
        CHECK(L->turn == TURN_RIGHT || L->race == RACE_OVER); return true;
    }
    if (L->mode == LEARN_ECHO) { for (int i = 0; i < 4000 && L->turn == TURN_LISTEN; i++) block(256); for (int i = 0, n = L->count; i < n; i++) tap(L->phrase[i]); CHECK(L->turn == TURN_RIGHT); return true; }
    if (!agar_exercise(L->mode) || agar_in_play(L)) return false;
    if (agar_ear_chooses(L)) {
        agar_field all[AGAR_FIELDS]; int n = agar_ear_fields(S, all);
        for (int i = 0; L->turn != TURN_RIGHT && i < 200; i++) { int at = 0; while (at < n && all[at].item != L->answer[L->done]) at++; CHECK(at < n); tap(all[at].key); n = agar_ear_fields(S, all); }
    } else if (agar_see_builds(L) && L->kind == ABOUT_RHYTHM) { int each = 16 / (L->row_steps ? L->row_steps : 16); for (int i = 0; i < 16; i++) if (L->row[0] >> i & 1 && !(L->have >> i & 1) && L->turn != TURN_RIGHT) tap(i * each); if (L->turn != TURN_RIGHT) return false; }
    else for (int i = 0; L->turn != TURN_RIGHT && i < 200; i++) { int at = L->done; if (agar_see_builds(L)) for (at = 0; at < L->count && L->have >> at & 1;) at++; CHECK(at < L->count); tap(key_of(L->answer[at], agar_see_builds(L) && L->mode == LEARN_GAME ? 4 : 5)); }
    CHECK(L->turn == TURN_RIGHT);
    return true;
}

static bool level_is_there(const agar_task *t) { return agar_exercise(t->mode) ? t->item < AGAR_SUBJECTS && t->level && t->level <= agar_levels(t->mode, t->item) : !t->level; }

static int go_through(int item, int answers) {  // a day, to its end
    int right = 0, asked = 0, parts = 0; bool was[AGAR_TASKS] = {false};
    while (L->day) {
        CHECK(L->day == item + 1 && L->tasks && L->task < L->tasks && !L->between && parts < AGAR_TASKS);
        const agar_task t = L->plan[L->task]; int task = L->task, end = 0; CHECK(!was[task] && !(L->over >> task & 1)); was[task] = true; parts++;
        CHECK(S->view == AV_KEYS && L->mode == (t.mode == LEARN_RACE ? LEARN_FIND : t.mode) && (t.mode == LEARN_PAGE ? L->item : L->kind) == t.item && L->race == (t.mode == LEARN_RACE ? RACE_WAITS : RACE_OFF));
        if (agar_exercise(t.mode)) { seconds(.15); CHECK(L->level == t.level && (!t.staff || L->staff)); look(); int lit = 0; for (int k = 80; k < 92; k++) lit += seen[k].color != 0; CHECK(lit == L->tasks && seen[80 + task].color == AGAR_COLOR(3, 7)); CHECK(strstr(facts(), "Part ") && strlen(facts()) < 158); }
        CHECK(strlen(asks()) < 62 && strlen(tells()) < 158);
        if (L->race) {
            for (int i = 0; i < 200 && L->race != RACE_OVER; i++) { answer(); seconds(.6); } CHECK(L->race == RACE_OVER && L->score > 30 && strstr(asks(), "right")); double t0 = now_; while (L->race == RACE_OVER && L->day) block(256); CHECK(now_ - t0 > 3 && now_ - t0 < 5); continue;
        }
        for (int q = 0; q < 200 && L->task == task && L->day && !L->between; q++) {
            int turns = L->turns; bool page = L->mode == LEARN_PAGE; CHECK(turns < t.goal); CHECK(L->right == right && L->asked == asked);
            bool good = q < answers && !page && answer(); int level = L->level;
            if (good) { CHECK(agar_exercise(t.mode) ? L->level == t.level : true); double t0 = now_; while (now_ - t0 < 8 && L->day && L->turns == turns && !L->between) block(256); CHECK(now_ - t0 < 7); right++; asked++; } else { tap(NEXT); asked += !page; }
            if (L->day && L->task == task && !L->between) CHECK(page ? L->example == q + 1 : L->turns == turns + 1 && L->level == level);
            else if (!page) CHECK(turns == t.goal - 1);
            end = q + 1;
        }
        CHECK(end > 1 || t.goal == 1);
        if (!L->day) break;
        CHECK(L->over >> task & 1 || L->mode == LEARN_PAGE || L->task != task);
        if (L->between) {
            CHECK(!strncmp(asks(), "Part ", 5) && !strncmp(tells(), "Now ", 4) && strlen(tells()) > 8); int n = sounds; if (!agar_no_note(L, 20)) { tap(20); CHECK(sounds > n && L->between); }
            if (rand() % 2) tap(NEXT); else { double t0 = now_; while (L->between) block(256); CHECK(now_ - t0 < 2.6); }
        }
    }
    CHECK(L->mode == LEARN_LIST && L->kind == LIST_TRAIN && L->between == item + 1 && strstr(asks(), " is done"));
    char want[40]; snprintf(want, sizeof want, "%d of %d right at once", right, asked); CHECK(!strncmp(tells(), want, strlen(want)));
    return parts;
}

static void courses(void) {
    int all = 0;
    for (int k = 0; k < AGAR_COURSES; k++) {
        const char *about; CHECK(agar_course(k, &about)[0] && strlen(about) > 20 && strlen(about) < 60);
        for (int day = 0; day < AGAR_DAYS; day++) {
            agar_task t[AGAR_TASKS]; int n; const char *name = agar_day(k, day, t, &n); CHECK(strlen(name) > 3 && strlen(name) < 30 && n >= 4 && n <= AGAR_TASKS);
            for (int i = 0; i < n; i++) {
                char what[48]; agar_task_name(&t[i], what); CHECK(strlen(what) > 4 && strlen(what) < 47); CHECK(level_is_there(&t[i]) && t[i].goal);
                CHECK(t[i].mode == LEARN_PAGE ? t[i].item < agar_pages() && t[i].item != AGAR_PAPER : t[i].mode == LEARN_FIND || t[i].mode == LEARN_RACE ? t[i].item < AGAR_FIND_KINDS : t[i].mode == LEARN_FADE || t[i].mode == LEARN_ECHO ? t[i].item < AGAR_WAYS : agar_exercise(t[i].mode));
                for (int j = 0; j < i; j++) CHECK(memcmp(&t[i], &t[j], sizeof *t));
            }
        }
        reset(); agar_today(c, 20000); seconds(.1); agar_pattern was = S->p;
        for (int day = 0; day < AGAR_DAYS; day++) {
            open_(LEARN_LIST, LIST_TRAIN); look(); CHECK(seen[k * 16 + day].color == AGAR_COLOR(agar_course_hue(k), 4) && !strcmp(seen[SHOW].label, "Map")); CHECK(agar_next_day(M, k) == day);
            if (day % 3 == 2) open_(LEARN_DAY, k * 16 + day); else if (day % 3) tap(NEXT); else tap(k * 16 + day);
            all += go_through(k * 16 + day, 2); CHECK(M->days[k] == (1u << (day + 1)) - 1);
        }
        CHECK(!memcmp(&was, &S->p, sizeof was) && agar_next_day(M, k) == AGAR_DAYS); look(); for (int d = 0; d < 15; d++) CHECK(seen[k * 16 + d].color == AGAR_COLOR(agar_course_hue(k), 6));
    }
    printf("courses: 80 days with %d parts, played to the end\n", all);
}

static void today(void) {
    int date = 20500, met[LEARN_MODES][AGAR_SUBJECTS] = {{0}}, different = 0; reset(); agar_today(c, date); seconds(.1);
    for (int day = 0; day < 40; day++) {
        agar_today(c, ++date); seconds(.05); hold(PETRI); CHECK(L->mode == LEARN_LIST && !L->kind); look(); CHECK(!strcmp(seen[SHOW].label, "Train")); tap(SHOW); CHECK(L->kind == LIST_TRAIN); look(); CHECK(!strcmp(seen[80].label, "Today"));
        tap(80 + rand() % 4); CHECK(L->day == AGAR_TODAY + 1 && L->tasks == AGAR_TASKS); int games = 0;
        for (int i = 0; i < L->tasks; i++) {
            const agar_task *t = &L->plan[i]; CHECK(level_is_there(t)); int subject = t->mode == LEARN_FADE ? ABOUT_SCALES : t->mode == LEARN_ECHO ? ABOUT_SOLOS : t->item; different += !met[t->mode][subject]; met[t->mode][subject]++;
            games += t->mode == LEARN_GAME || t->mode == LEARN_FADE || t->mode == LEARN_ECHO; for (int j = 0; j < i; j++) CHECK(L->plan[j].mode != t->mode || L->plan[j].item != t->item);
        }
        CHECK(games >= 1); if (!day) CHECK(games <= 3 && L->plan[0].mode == LEARN_FIND && L->plan[0].item == ABOUT_NOTES);
        // left in the middle: the same plan, and it goes on where it stopped
        if (day % 4 == 1) {
            agar_task plan[AGAR_TASKS]; memcpy(plan, L->plan, sizeof plan); int first = L->task; while (L->task == first) tap(NEXT); int second = L->task; CHECK(second == 1 && L->over == 1);
            if (day % 8 == 1) tap(EUCLID); else tap(PETRI); CHECK(!L->day); open_(LEARN_LIST, LIST_TRAIN); agar_field all[AGAR_FIELDS]; agar_memory m; agar_memory_read(c, &m); agar_list_fields(S, &m, all); CHECK(!strcmp(all[80].about, "1 of 8 parts done"));
            tap(81); CHECK(!memcmp(plan, L->plan, sizeof plan) && L->task == 1 && L->over == 1);
            char text[AGAR_MEMORY_TEXT]; int n = agar_memory_save(c, text, sizeof text); CHECK(n > 0); reset(); CHECK(agar_memory_load(c, text, n)); agar_today(c, date); seconds(.1); CHECK(M->date == date); open_(LEARN_DAY, AGAR_TODAY); CHECK(!memcmp(plan, L->plan, sizeof plan) && L->task == 1); while (L->day) { if (rand() % 3 || !answer()) tap(NEXT); else seconds(3); } CHECK(M->today.over == 255);
        } else go_through(AGAR_TODAY, 3);
        CHECK(M->in_a_row == day + 1 && M->last_date == date); agar_memory m; agar_memory_read(c, &m); agar_field all[AGAR_FIELDS]; agar_list_fields(S, &m, all); CHECK(!strcmp(all[80].about, "Done. Tap for one more"));
        if (day == 5) { tap(80); CHECK(L->day && !L->over); }  // one more on the same day
    }
    CHECK(different == 40);  // everything on the map comes up in time
    agar_today(c, date + 3); seconds(.1); open_(LEARN_DAY, AGAR_TODAY); go_through(AGAR_TODAY, 0); CHECK(M->in_a_row == 1);
    // what is missed is there on the next day
    for (int mode = LEARN_FIND; mode <= LEARN_SEEK; mode++) for (int subject = 0; subject < AGAR_SUBJECTS; subject++) {
        int count, first = agar_memory_first(mode, subject, &count); if (!count || mode == LEARN_FADE || (agar_exercise(mode) && !agar_levels(mode, subject)) || mode == LEARN_GAME || (mode == LEARN_BUILD && (subject == ABOUT_SOLOS || subject == ABOUT_RHYTHM))) continue;
        for (int i = 0; i < MEM_ITEMS; i++) M->item[i].need = 0;
        for (int i = 0; i < 3 && i < count; i++) M->item[first + i].need = 250;
        agar_today(c, ++date + 3); seconds(.1); open_(LEARN_DAY, AGAR_TODAY); bool there = false; for (int i = 0; i < L->tasks; i++) there |= L->plan[i].mode == mode && L->plan[i].item == subject; CHECK(there); open_(LEARN_OFF, 0);
    }
    // nobody says what day it is
    reset(); open_(LEARN_DAY, AGAR_TODAY); CHECK(L->tasks == AGAR_TASKS); go_through(AGAR_TODAY, 1); CHECK(!M->in_a_row); tap(80); CHECK(L->day && !L->over);
}

static void races(void) {
    static const int KINDS[5] = {0, 1, 4, 3, 6};
    reset(); int best[7] = {0};
    for (int round = 0; round < 3; round++) for (int i = 0; i < 5; i++) {
        int kind = KINDS[i]; open_(LEARN_LIST, LIST_TRAIN); tap(86 + 2 * i + rand() % 2); CHECK(L->mode == LEARN_FIND && L->race == RACE_WAITS && L->kind == kind && L->race_best == best[kind]); seconds(20); CHECK(L->race == RACE_WAITS); look(); for (int k = 80; k < 96; k++) CHECK(seen[k].color == AGAR_COLOR(6, 5));
        int n = sounds, right = 0; double t0 = now_, wait = .7 + rand() % 3 * .4; tap(82); CHECK(n == sounds && L->race == RACE_WAITS);  // the time is no key to play
        while (L->race != RACE_OVER) {
            CHECK(L->ask != ASK_EVERY && (L->from_key == NO_KEY || L->from_key < 80)); CHECK(now_ - t0 < 62);
            if (L->turn != TURN_RIGHT) { if (rand() % 6 == 0) { int pc = agar_pitch_class(L->wanted); tap(key_of((pc + 1) % 12, 5)); if (L->race == RACE_OVER) break; CHECK(L->turn == TURN_WRONG && L->blink < 80); int score = L->score; tap(L->blink); if (L->race == RACE_OVER) break; CHECK(L->turn == TURN_RIGHT && L->score == score); } else { answer(); if (L->turn == TURN_RIGHT) right++; } if (L->race == RACE_ON) CHECK(L->score == right); }
            if (now_ - t0 > 31 && now_ - t0 < 33) { look(); int lit = 0; for (int k = 80; k < 96; k++) lit += seen[k].color == AGAR_COLOR(6, 5); CHECK(lit >= 7 && lit <= 8); }
            seconds(wait);
        }
        CHECK(fabs(now_ - t0 - 60) < 2.5 && L->score >= right - 1 && L->score > 20); char want[30]; snprintf(want, sizeof want, "%d right", L->score); CHECK(!strcmp(asks(), want)); CHECK(strstr(tells(), !best[kind] ? "first" : L->score > best[kind] ? "new best" : L->score == best[kind] ? "As good" : "another"));
        if (L->score > best[kind]) best[kind] = L->score; CHECK(M->race[kind] == best[kind]); look(); int lights = 0; for (int k = 0; k < 80; k++) lights += seen[k].color == AGAR_COLOR(6, 6); CHECK(lights == L->score);
        n = L->score; tap(30); CHECK(L->race == RACE_OVER && L->score == n); if (i % 2) tap(NEXT); else tap(85); CHECK(L->race == RACE_WAITS && !L->score);
        tap(key_of(0, 5)); CHECK(L->race == RACE_ON); seconds(5); if (round) tap(EUCLID); else open_(LEARN_LIST, LIST_MAP); CHECK(!L->race); seconds(60); CHECK(!L->race);
    }
    // an ordinary round of Praxis has no clock, and all six rows
    open_(LEARN_FIND, 0); CHECK(!L->race); int n = sounds; tap(90); CHECK(sounds > n); char text[AGAR_MEMORY_TEXT]; n = agar_memory_save(c, text, sizeof text); reset(); CHECK(agar_memory_load(c, text, n)); block(64); for (int i = 0; i < 5; i++) CHECK(M->race[KINDS[i]] == best[KINDS[i]]);
}

static void leaving(void) {
    reset(); agar_today(c, 20000); open_(LEARN_DAY, 16 + 3); CHECK(L->tasks == 4 && L->mode == LEARN_HEAR);
    tap(82); CHECK(L->task == 2 && L->kind == ABOUT_CHORDS && L->level == 1); tap(82); CHECK(L->task == 2); tap(91); CHECK(L->task == 2);  // the parts, in any order
    for (int i = 0; i < 15 && !L->between; i++) tap(NEXT); CHECK(L->between && L->over == 4); tap(80); CHECK(L->task == 0 && !L->between); tap(EUCLID); CHECK(!L->day && S->view == AV_STEPS); tap(PETRI); open_(LEARN_DAY, 19); CHECK(L->over == 4 && L->task == 0);
    // another scale in the middle: the same part goes on
    tap(NEXT); CHECK(L->turns == 1); S->p.t[S->cur].v[AP_ROOT] = 5; block(64); CHECK(L->day && L->turns == 1 && L->mode == LEARN_HEAR && L->level == 4); while (!L->between) tap(NEXT); S->p.t[S->cur].v[AP_ROOT] = 7; seconds(3); CHECK(L->task == 1 && !L->between);
    // something else from the map closes the day, and it is still there later
    open_(LEARN_NAME, 0); CHECK(!L->day && L->level == 1); tap(82); CHECK(L->level == 3); open_(LEARN_LIST, LIST_TRAIN); tap(NEXT); CHECK(L->day == 20 && L->over == 5 && L->task == 1); hold(PETRI); CHECK(!L->day && L->mode == LEARN_LIST && !L->kind);
    // its level is its own: right ones open levels on the map, but the part stays as it is
    reset(); open_(LEARN_DAY, 16); int kind = L->kind, level = L->level; for (int i = 0; i < 5; i++) { while (!answer()) tap(NEXT); seconds(4); if (L->task == 0 && !L->between) CHECK(L->level == level && L->kind == kind); } CHECK(M->rank[0][kind].reached > 1 && M->rank[0][kind].level > 1); open_(LEARN_HEAR, kind); CHECK(L->level == M->rank[0][kind].level);
    // a page: Next is its next example, then the next part. Show me plays it
    reset(); open_(LEARN_DAY, 0); CHECK(L->mode == LEARN_PAGE && L->item == 58); int n = agar_page_examples(S, 58); tap(SHOW); CHECK(L->now >= 0 || L->turn == TURN_LISTEN || sounds); for (int i = 1; i < n; i++) { tap(NEXT); CHECK(L->mode == LEARN_PAGE && L->example == i); } tap(NEXT); CHECK(L->task == 1 && L->mode == LEARN_NAME && L->over == 1);
    // nonsense in the memory
    static const char *const BAD[] = {"learn 1\ntoday 5 8 0\npart 0 99 3 1 5 0\nend\n", "learn 1\ntoday 0 3 255\nend\n", "learn 1\nat 255 255\ncourse 9 7\ncourse 1 99999\nrace 9 9\nseen 99 99 99\nend\n", "learn 1\ntoday 0 1 0\npart 0 7 1 44 5 0\nend\n", "learn 1\ntoday 0 1 0\npart 0 3 200 0 5 0\nend\n"};
    for (int i = 0; i < 5; i++) { reset(); CHECK(agar_memory_load(c, BAD[i], (int)strlen(BAD[i]))); block(64); CHECK(!M->today.count); open_(LEARN_LIST, LIST_TRAIN); look(); tap(NEXT); CHECK(L->day); for (int q = 0; q < 30; q++) tap(NEXT); }
    // an older one without days, as 0.1.55 wrote it
    const char *old = "learn 1\npage 12 find 9 echo 5 follow 60\nread 5 0 0 0\nitem 3 90 2 3 0\nitem 14 0 9 0 5\nfade 1 0 95 2\nend\n"; reset(); CHECK(agar_memory_load(c, old, (int)strlen(old))); agar_today(c, 20000); block(64); CHECK(M->find_best == 9 && M->item[3].need == 90 && M->date == 20000); open_(LEARN_DAY, AGAR_TODAY); bool there = false; for (int i = 0; i < 8; i++) there |= L->plan[i].mode == LEARN_FIND && L->plan[i].item == ABOUT_INTERVALS; CHECK(there);
}

static void rhythms(void) {  // thousands of them, at every level
    static const int MODES[2] = {LEARN_NAME, LEARN_HEAR}; reset();
    for (int m = 0; m < 2; m++) for (int level = 1; level <= agar_levels(MODES[m], ABOUT_RHYTHM); level++) { open_(MODES[m], ABOUT_RHYTHM); if (level > 1) tap(79 + level); for (int i = 0; i < 400; i++) { CHECK(L->level == level && four_rows()); tap(NEXT); } }
}

static void mashing(void) {
    srand(getenv("SEED") ? (unsigned)atoi(getenv("SEED")) : 7);
    for (int round = 0; round < 24; round++) {
        reset(); agar_today(c, 20000); agar_pattern was = S->p; bool down[128] = {false}; open_(round % 3 ? LEARN_DAY : LEARN_RACE, round % 3 ? rand() % 81 : rand() % 7);
        for (int i = 0; i < 3000; i++) {
            int k = rand() % 6 ? rand() % 96 : rand() % 3 ? NEXT : (int[]){SHOW, 80 + rand() % 16, NEXT}[rand() % 3]; down[k] = !down[k]; key(k, down[k]); if (rand() % 9 == 0) seconds(rand() % 300 / 100.); if (rand() % 90 == 0) agar_today(c, 20000 + rand() % 5);
            CHECK(L->mode && S->view == AV_KEYS);
            if (rand() % 120 == 0) open_((int[]){LEARN_DAY, LEARN_RACE, LEARN_PART, LEARN_LIST}[rand() % 4], rand() % 100); if (rand() % 40 == 0) { look(); agar_words w; agar_practice_words(S, &w); CHECK(!L->mode || w.ask[0]); CHECK(!L->day || (L->tasks && L->task < L->tasks && L->turns <= L->plan[L->task].goal)); }
        }
        CHECK(!memcmp(&was, &S->p, sizeof was)); for (int q = 0; q < 128; q++) if (down[q]) key(q, 0); open_(LEARN_OFF, 0); seconds(4); CHECK(!c->voice_count);
    }
}

int main(void) {
    c = calloc(1, sizeof *c); agar_init(c); srand(getenv("SEED") ? (unsigned)atoi(getenv("SEED")) : 3);
    courses(); today(); races(); leaving(); rhythms(); mashing();
    printf("train: all checks pass\n"); agar_free(c); free(c); return 0;
}
