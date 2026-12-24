// What to practice, and in which order. A day is a list of parts, and each part is something from the map with a number of
// questions. When its questions are over the next part opens by itself.
//
//   Today     eight parts, about ten minutes: what you missed, what you began, something new and a game
//   courses   five of them with 16 days each. The days are written down here
//   a race    questions of Praxis for 60 seconds (practice.c asks them)
//
// Nothing is locked. What you do here counts on the map as well.
#include "practice.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COUNT(a) (int)(sizeof(a) / sizeof *(a))
#define WHITE 7
static int clamp(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }

// ---------------------------------------------------------------- the courses

// Words for a part: P page. F Praxis. S Praxis with levels. N Onomazein. B Synthesis. H Akroasthai. G a game. D Fade. E Echo. R a race.
// Then its page, way or subject (0 notes, 1 intervals, 2 scales, 3 keys, 4 chords, 5 progressions, 6 solos or everything, 7 rhythm),
// .level, *questions and s for the staff.
typedef struct { const char *name, *parts; } day_;
static const struct { const char *name, *about; uint8_t hue; day_ day[AGAR_DAYS]; } COURSES[AGAR_COURSES] = {
    {"First steps", "From the names of the notes to your first chords", 2, {
        {"Seven letters", "P58 N0.1 G0.1 B0.1 H0.1"}, {"Sharps and flats", "P59 F0 N0.2 G0.2 H0.1"}, {"The same note again", "P60 F0 G1.1 N0.3 H0.2"}, {"Half and whole steps", "P0 F0 B0.2 G0.2 G7.1"},
        {"What an interval is", "P1 F1 N1.1 H1.1 G1.2"}, {"Thirds", "P3 F1 B1.1 H1.1 G1.2"}, {"Fourth and fifth", "P4 F1 N1.1 B1.1 H1.2"}, {"The major scale", "P10 F2 D0 H2.1 E0"},
        {"The minor scale", "P11 F2 N2.1 H3.1 D0"}, {"The beat", "P42 B7.1 N7.1 G7.1 H7.1"}, {"Major and minor chords", "P21 F4 N4.1 H4.1 G4.1"}, {"Chords of your own", "P23 B4.1 F4 H4.1 G4.1"},
        {"What a key is", "P13 N3.1 F3 G3.1 H3.1"}, {"Home, away, back", "P27 F5 H5.1 G5.1 N5.1"}, {"Five notes for solos", "P38 D0 E0 H2.1 B2.1"}, {"A look back", "F6 N0.3 H1.2 B4.1 G7.2 R6"}}},
    {"Ear", "Notes, intervals, chords and tunes, by listening", 10, {
        {"Notes and chords", "H0.1 H3.1 H1.1 E0"}, {"The whole scale", "H0.2 H3.2 H1.1 E0"}, {"Above and below", "H0.3 H1.2 H4.1 E0"}, {"Two notes", "H0.4 H1.2 H4.1 H7.1"},
        {"All twelve intervals", "P1 H1.3 H2.1 H4.2 E1"}, {"Up or down", "H1.4 H0.5 H2.1 H7.2"}, {"Both at once", "H1.5 H4.2 H0.5 H5.1"}, {"Where is home?", "H3.3 H5.1 H1.5 B7.6 E3"},
        {"7th chords", "P24 H4.3 H1.6 H0.6 G4.1"}, {"Chords that follow", "H5.2 H3.4 H4.3 H7.3 G4.2"}, {"Modes", "P35 H6.1 H2.2 H0.6 E0"}, {"Two chords in a row", "H5.3 H4.6 H6.2 H1.7"},
        {"A longer way", "H3.5 H5.3 H0.7 H7.4 E2"}, {"Which note is lowest?", "P23 H4.8 H4.7 H5.4 H6.3"}, {"Quick ears", "H1.8 H0.8 H2.6 H7.5 G4.3"}, {"A whole tune", "H0.9 H5.4 H3.6 B7.7 E4"}}},
    {"Reading", "Notes, keys, chords and rhythms on a staff", 14, {
        {"The staff", "P61 N0.1s N0.2s B0.1s"}, {"Higher and lower", "N0.2s B0.1s G0.1 G0.5"}, {"Sharps and flats", "N0.3s B0.2s N1.1s G0.5"}, {"Written rhythm", "P63 N7.1s B7.1s N7.2s"},
        {"The bass clef", "P62 N0.4s B0.2s N1.1s"}, {"Key signatures", "P14 N3.1s N0.6s B3.1s"}, {"Three in a row", "N0.5s B0.3s N1.2s B7.2s"}, {"All the major keys", "P15 N3.2s N0.6s B3.2s N7.3s"},
        {"Scales on paper", "N2.1s B2.1s N0.7s N1.3s"}, {"Chords on paper", "N4.1s B4.1s N1.3s N7.3s"}, {"Minor keys", "P18 N3.3s B3.3s B0.4s N1.5s"}, {"Off the beat", "P46 N7.3s B7.3s B0.5s N1.4s"},
        {"A quick look", "N0.9s G0.8 N3.4s N4.3s"}, {"Notes from anywhere", "B0.6s N1.6s N4.3s N7.5s"}, {"Other clefs", "N0.8s B0.7s N1.9s N2.2s"}, {"A whole page", "B0.8s N0.10s N5.2s N7.7s N3.5s"}}},
    {"Harmony", "Keys, chords, and what they do next to each other", 12, {
        {"The circle of fifths", "P17 F3 G3.1 N3.1 H3.1"}, {"The order of the sharps", "P16 B3.1 G3.2 N3.1 F3"}, {"Triads", "P21 N4.1 B4.1 H4.1 F4"}, {"Dim and aug", "P22 N4.1 B4.1 H4.1 G4.1"},
        {"Relative minor", "P18 F3 N3.3 G3.3 H3.2"}, {"The seven chords", "P26 F5 N5.1 H5.1 B5.1"}, {"Inversions", "P23 N4.6 B4.2 H4.2 G4.2"}, {"Home, away, back", "P27 F5 N5.2 H5.1 G5.1"},
        {"Why V goes to I", "P28 B5.1 H5.2 N5.2 G3.4"}, {"7th chords", "P24 N4.3 B4.3 H4.3 F4"}, {"ii V I", "P33 B5.2 N5.4 H5.2 G5.2"}, {"Numerals", "P30 F5 B5.2 H5.3 G5.3"},
        {"Chords in minor", "P32 N5.2 N3.4 B3.3 H5.3"}, {"Sus chords", "P25 N4.2 B4.2 H4.2 G4.2"}, {"The blues", "P34 F4 N5.4 H5.4 G5.4"}, {"All the way round", "G3.5 B5.3 N4.7 H5.4 R3"}}},
    {"Solos", "Modes, blue notes, chord notes and good time", 5, {
        {"Five notes", "P38 D0 E0 H2.1 B2.1"}, {"In 3rds", "D1 F1 B1.1 E0 G1.1"}, {"The blues scale", "P39 N2.1 E0 G7.1 S7.1"}, {"Chord notes first", "P41 D4 G5.1 F4 E1"},
        {"Off the beat", "P46 G7.3 B7.3 S7.2 E3"}, {"Modes", "P35 N6.1 B6.1 H6.1 S6.1"}, {"The bright ones", "P36 N6.2 B6.2 H6.2 G5.1"}, {"The dark ones", "P37 H6.2 S6.1 B6.3 D2"},
        {"Blue notes", "P40 S6.2 G5.2 E1 H7.2"}, {"3rds and 7ths", "S6.4 G5.3 F4 D3 G1.3"}, {"Swing and triplets", "P45 G7.4 B7.4 S7.4 H7.5"}, {"Which scale fits?", "S6.3 N6.3 H6.3 E2"},
        {"A half step away", "S6.6 S6.5 G5.4 E4"}, {"Solo over ii V I", "P33 S6.7 G5.3 B5.2 E1"}, {"Without the lights", "G5.5 D5 G7.6 H6.4 S6.7"}, {"A whole solo", "S6.8 G5.7 G7.5 E5 R1"}}}};

static int seconds_each(int mode, int subject, int level) {  // tenths of a second for one question, more or less
    static const uint16_t GAME[AGAR_SUBJECTS] = {40, 40, 100, 250, 380, 260, 100, 80};
    int base = mode == LEARN_FIND ? 50 : mode == LEARN_NAME ? 55 : mode == LEARN_BUILD ? 85 : mode == LEARN_HEAR ? 85 : mode == LEARN_SEEK ? 65 : mode == LEARN_GAME ? GAME[clamp(subject, 0, 7)] : mode == LEARN_FADE ? 125 : 95;
    return level > 1 ? base + base * (level - 1) / 12 : base;
}
static uint8_t questions(int mode, int subject, int level) { return (uint8_t)clamp((750 + seconds_each(mode, subject, level) / 2) / seconds_each(mode, subject, level), 2, 15); }

const char *agar_course(int course, const char **about) {
    course = clamp(course, 0, AGAR_COURSES - 1);
    if (about) *about = COURSES[course].about;
    return COURSES[course].name;
}
int agar_course_hue(int course) { return COURSES[clamp(course, 0, AGAR_COURSES - 1)].hue; }

const char *agar_day(int course, int day, agar_task out[AGAR_TASKS], int *count) {
    static const char LETTERS[] = "PFSNBHGDER";
    static const uint8_t MODES[] = {LEARN_PAGE, LEARN_FIND, LEARN_SEEK, LEARN_NAME, LEARN_BUILD, LEARN_HEAR, LEARN_GAME, LEARN_FADE, LEARN_ECHO, LEARN_RACE};
    const day_ *d = &COURSES[clamp(course, 0, AGAR_COURSES - 1)].day[clamp(day, 0, AGAR_DAYS - 1)];
    int n = 0;
    for (const char *p = d->parts; out && *p && n < AGAR_TASKS;) {
        const char *letter = strchr(LETTERS, *p);
        char *end;
        if (!letter) { p++; continue; }
        agar_task *t = &out[n++];
        memset(t, 0, sizeof *t);
        t->mode = MODES[letter - LETTERS];
        t->item = (uint8_t)strtol(p + 1, &end, 10);
        if (*end == '.') t->level = (uint8_t)strtol(end + 1, &end, 10);
        t->goal = t->mode == LEARN_PAGE || t->mode == LEARN_RACE ? 1 : questions(t->mode, t->item, t->level);
        if (*end == '*') t->goal = (uint8_t)strtol(end + 1, &end, 10);
        if (*end == 's') { t->staff = 1; end++; }
        p = end;
    }
    if (count) *count = n;
    return d->name;
}

int agar_next_day(const agar_memory *m, int course) {
    int day = 0;
    while (day < AGAR_DAYS && m->days[course] >> day & 1) day++;
    return day;
}

// ---------------------------------------------------------------- Today

// In this order new things come in: every subject early, what is easy first.
static const uint8_t PATH[][2] = {
    {LEARN_FIND, ABOUT_NOTES}, {LEARN_GAME, ABOUT_NOTES}, {LEARN_NAME, ABOUT_NOTES}, {LEARN_HEAR, ABOUT_NOTES}, {LEARN_FIND, ABOUT_INTERVALS}, {LEARN_HEAR, ABOUT_INTERVALS}, {LEARN_GAME, ABOUT_RHYTHM}, {LEARN_BUILD, ABOUT_NOTES},
    {LEARN_GAME, ABOUT_INTERVALS}, {LEARN_NAME, ABOUT_INTERVALS}, {LEARN_HEAR, ABOUT_KEYS}, {LEARN_FIND, ABOUT_SCALES}, {LEARN_FADE, ABOUT_SCALES}, {LEARN_NAME, ABOUT_CHORDS}, {LEARN_HEAR, ABOUT_CHORDS}, {LEARN_GAME, ABOUT_CHORDS},
    {LEARN_BUILD, ABOUT_RHYTHM}, {LEARN_HEAR, ABOUT_RHYTHM}, {LEARN_FIND, ABOUT_KEYS}, {LEARN_NAME, ABOUT_KEYS}, {LEARN_GAME, ABOUT_KEYS}, {LEARN_BUILD, ABOUT_INTERVALS}, {LEARN_ECHO, ABOUT_SOLOS}, {LEARN_BUILD, ABOUT_CHORDS},
    {LEARN_FIND, ABOUT_CHORDS}, {LEARN_NAME, ABOUT_SCALES}, {LEARN_HEAR, ABOUT_SCALES}, {LEARN_BUILD, ABOUT_SCALES}, {LEARN_FIND, ABOUT_PROGRESSIONS}, {LEARN_HEAR, ABOUT_PROGRESSIONS}, {LEARN_NAME, ABOUT_PROGRESSIONS}, {LEARN_GAME, ABOUT_PROGRESSIONS},
    {LEARN_BUILD, ABOUT_PROGRESSIONS}, {LEARN_BUILD, ABOUT_KEYS}, {LEARN_NAME, ABOUT_RHYTHM}, {LEARN_SEEK, ABOUT_RHYTHM}, {LEARN_SEEK, ABOUT_SOLOS}, {LEARN_NAME, ABOUT_SOLOS}, {LEARN_HEAR, ABOUT_SOLOS}, {LEARN_BUILD, ABOUT_SOLOS}};

static bool plays_game(int mode) { return mode == LEARN_GAME || mode == LEARN_FADE || mode == LEARN_ECHO; }
static bool begun(const agar_memory *m, int mode, int subject) {
    if (m->seen[mode][subject]) return true;
    if (agar_exercise(mode)) return m->rank[mode - LEARN_HEAR][subject].reached > 0;
    if (mode == LEARN_ECHO) return m->echo_best > 0;
    int count, first = agar_memory_first(mode, subject, &count);
    for (int i = 0; i < count; i++) if (m->item[first + i].right || m->item[first + i].wrong) return true;
    return false;
}
static bool finished(const agar_memory *m, int mode, int subject) { return agar_exercise(mode) && m->rank[mode - LEARN_HEAR][subject].reached > agar_levels(mode, subject); }
static int missed(const agar_memory *m, int mode, int subject) {  // how much of it wants practice. A game shares its questions with the row that asks for the same
    int count, first = agar_memory_first(mode, subject, &count), all = 0;
    if (mode == LEARN_FADE || mode == LEARN_ECHO) return 0;
    for (int i = 0; i < count; i++) if (m->item[first + i].need > 30) all += m->item[first + i].need;
    return plays_game(mode) ? all / 2 : all;
}

static void plan_today(agar_core *c) {
    agar_memory *m = &c->practice.memory;
    enum { ALL = sizeof PATH / sizeof *PATH };
    int kind[ALL] = {0}, got = 0;  // 1 missed, 2 begun, 3 new, 4 a game
    _Static_assert(ALL == 40, "every exercise of the map");
    for (int i = 0; i < 4; i++) {  // what was missed most
        int most = 0, at = -1;
        for (int k = 0; k < ALL; k++) { int n = kind[k] || !begun(m, PATH[k][0], PATH[k][1]) ? 0 : missed(m, PATH[k][0], PATH[k][1]); if (n > most) { most = n; at = k; } }
        if (at < 0) break;
        kind[at] = 1; got++;
    }
    bool game = false;
    for (int k = 0; k < ALL; k++) game |= kind[k] && plays_game(PATH[k][0]);
    for (int i = got; i < 7 - !game; i++) {  // what waits longest: it was begun, and there is more to come. The last one is new
        int at = -1, oldest = 0;
        uint32_t luck = 0;
        for (int k = 0; k < ALL && i < 6 - !game; k++) {
            int mode = PATH[k][0], subject = PATH[k][1];
            if (kind[k] || !begun(m, mode, subject) || finished(m, mode, subject)) continue;
            int since = m->date && m->seen[mode][subject] && m->date >= m->seen[mode][subject] ? m->date - m->seen[mode][subject] : 1;
            uint32_t die = agar_dice(c, 1000);
            if (since < oldest || (since == oldest && die <= luck)) continue;
            oldest = since; luck = die; at = k;
        }
        for (int k = 0; k < ALL && at < 0; k++) if (!kind[k] && !begun(m, PATH[k][0], PATH[k][1]) && !(game && plays_game(PATH[k][0]))) at = k;
        for (int k = 0; k < ALL && at < 0; k++) if (!kind[k]) at = k;  // there is nothing new any more
        kind[at] = 2; got++;
        game |= plays_game(PATH[at][0]);
    }
    for (int tries = 0; got < AGAR_TASKS && tries < 400; tries++) {  // and a game, if there is none yet
        int k = tries < 200 ? (int)agar_dice(c, ALL) : tries % ALL;
        if (kind[k] || (tries < 300 && (!plays_game(PATH[k][0]) || (tries < 100 && !begun(m, PATH[k][0], PATH[k][1]))))) continue;
        if (tries < 200 && k > 15 && !begun(m, PATH[k][0], PATH[k][1])) continue;
        kind[k] = 4; got++;
    }
    static const uint8_t ROWS[] = {LEARN_FIND, LEARN_SEEK, LEARN_NAME, LEARN_BUILD, LEARN_HEAR, LEARN_FADE, LEARN_ECHO, LEARN_GAME};  // down the map, the games last
    memset(&m->today, 0, sizeof m->today);
    m->today.date = m->date;
    for (int r = 0; r < COUNT(ROWS); r++) for (int k = 0; k < ALL; k++) {
        if (!kind[k] || PATH[k][0] != ROWS[r] || m->today.count == AGAR_TASKS) continue;
        int mode = PATH[k][0], subject = PATH[k][1], level = agar_exercise(mode) ? clamp(m->rank[mode - LEARN_HEAR][subject].level, 1, agar_levels(mode, subject)) : 0;
        int item = mode == LEARN_FADE || mode == LEARN_ECHO ? (int)agar_dice(c, begun(m, mode, subject) ? AGAR_WAYS : 1) : subject;
        m->today.task[m->today.count++] = (agar_task){(uint8_t)mode, (uint8_t)item, (uint8_t)level, questions(mode, subject, level), 0};
    }
}

// ---------------------------------------------------------------- one part after the other

const agar_task *agar_task_now(const agar_core *c) { return c->practice.day.day ? &c->practice.day.plan[c->practice.day.task] : NULL; }

void agar_train_copy(agar_core *c) {
    const agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    l->day = p->day.day; l->tasks = p->day.tasks; l->task = p->day.task; l->turns = p->day.turns;
    l->over = p->day.over; l->right = p->day.right; l->asked = p->day.asked;
    memcpy(l->plan, p->day.plan, sizeof l->plan);
}

void agar_train_seen(agar_core *c) {  // something was practiced today
    agar_memory *m = &c->practice.memory;
    const agar_learn *l = &c->song.learn;
    int subject = agar_learn_subject(l);
    if (l->mode > LEARN_PAGE && l->mode < LEARN_MODES && subject < AGAR_SUBJECTS) m->seen[l->mode][subject] = m->date ? m->date : 1;
}

static void open_part(agar_core *c, int task) {
    agar_practice *p = &c->practice;
    p->day.task = (uint8_t)task;
    p->day.turns = 0;
    p->day.steps = true;
    agar_open_item(c, p->day.plan[task].mode, p->day.plan[task].item);
    p->day.steps = false;
}

static void keep_place(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_memory *m = &p->memory;
    m->at.day = p->day.day;
    m->at.over = p->day.over;
    if (p->day.day == AGAR_TODAY + 1) m->today.over = p->day.over;
    agar_keep_memory(c);
}

bool agar_train_open(agar_core *c, int what, int item) {
    agar_practice *p = &c->practice;
    agar_memory *m = &p->memory;
    if (what == LEARN_PART) {
        if (p->day.day && item < p->day.tasks) open_part(c, item);
        return true;
    }
    if (what != LEARN_DAY) return false;
    item = clamp(item, 0, AGAR_TODAY);
    int count = 0, over = 0, first = 0;
    agar_task plan[AGAR_TASKS];
    memset(plan, 0, sizeof plan);
    if (item == AGAR_TODAY) {
        bool done = m->today.count && m->today.over == (1 << m->today.count) - 1;
        if (!m->today.count || m->today.date != m->date || done) plan_today(c);  // the same one until it is done, or until tomorrow
        count = m->today.count;
        over = m->today.over;
        memcpy(plan, m->today.task, sizeof plan);
    } else {
        agar_day(item / AGAR_DAYS, item % AGAR_DAYS, plan, &count);
        if (m->at.day == item + 1) over = m->at.over;  // it goes on where it stopped
    }
    if (over == (1 << count) - 1) over = 0;
    while (over >> first & 1) first++;
    p->day.day = (uint8_t)(item + 1);
    p->day.tasks = (uint8_t)count;
    p->day.over = (uint8_t)over;
    p->day.right = p->day.asked = 0;
    memcpy(p->day.plan, plan, sizeof plan);
    keep_place(c);
    open_part(c, first);
    return true;
}

static void day_done(agar_core *c) {  // back to the page with all the days, which says how it went
    agar_practice *p = &c->practice;
    agar_memory *m = &p->memory;
    int item = p->day.day - 1, right = p->day.right, asked = p->day.asked, tasks = p->day.tasks;
    if (item < AGAR_TODAY) m->days[item / AGAR_DAYS] |= (uint16_t)(1u << item % AGAR_DAYS);
    keep_place(c);
    agar_open_item(c, LEARN_LIST, LIST_TRAIN);  // this closes the day
    agar_learn *l = &c->song.learn;
    l->between = (uint8_t)(item + 1);
    l->right = (uint16_t)right;
    l->asked = (uint16_t)asked;
    l->tasks = (uint8_t)tasks;
    l->turn = TURN_RIGHT;
    agar_practice_say(c);
}

void agar_train_go_on(agar_core *c) {
    agar_practice *p = &c->practice;
    if (!p->day.day) return;
    for (int i = 1; i <= p->day.tasks; i++) {
        int task = (p->day.task + i) % p->day.tasks;
        if (!(p->day.over >> task & 1)) { open_part(c, task); return; }
    }
    day_done(c);
}

static void count_day(agar_core *c) {  // how many days without a break
    agar_memory *m = &c->practice.memory;
    if (!m->date || m->last_date == m->date) return;
    m->in_a_row = m->last_date && m->date == m->last_date + 1 ? (uint16_t)(m->in_a_row + 1) : 1;
    m->last_date = m->date;
}

bool agar_train_turn(agar_core *c, bool right) {
    agar_practice *p = &c->practice;
    agar_learn *l = &c->song.learn;
    if (l->mode > LEARN_PAGE) agar_train_seen(c);
    if (!p->day.day) return false;
    if (l->between) { agar_train_go_on(c); return true; }
    p->day.turns++;
    if (l->mode != LEARN_PAGE && !l->race) { p->day.asked++; p->day.right = (uint16_t)(p->day.right + right); }
    if (p->day.turns < p->day.plan[p->day.task].goal) { agar_train_copy(c); return false; }
    p->day.over |= (uint8_t)(1u << p->day.task);
    count_day(c);
    keep_place(c);
    if (p->day.over == (1 << p->day.tasks) - 1) { day_done(c); return true; }
    if (l->mode == LEARN_PAGE || l->race) { agar_train_go_on(c); return true; }  // no need to wait any longer
    agar_practice_stop(c);
    agar_train_copy(c);
    l->between = 1;
    l->blink = NO_KEY;
    l->limit = 0;
    agar_later(c, 2.4, THEN_PART);
    agar_practice_say(c);
    return true;
}

void agar_today(agar_core *c, int date) { atomic_store(&c->practice.date, clamp(date, 0, 65535)); }

// ---------------------------------------------------------------- names and words

bool agar_training(const agar_learn *l) { return l->day || l->race || (l->mode == LEARN_LIST && l->kind == LIST_TRAIN); }
bool agar_no_note(const agar_learn *l, int key) { return l->mode == LEARN_LIST || (l->race && key > 79) || (agar_exercise(l->mode) && !agar_ear_plays(l, key)); }

void agar_task_name(const agar_task *t, char out[48]) {
    const char *name = "";
    char way[40];
    if (t->mode == LEARN_PAGE) snprintf(out, 48, "%s", agar_page_title(t->item));
    else if (t->mode == LEARN_RACE) snprintf(out, 48, "Race: %s", t->item < AGAR_FIND_KINDS - 1 ? agar_subject(t->item) : "everything");
    else if (t->mode == LEARN_FADE || t->mode == LEARN_ECHO) snprintf(out, 48, "%s: %s", agar_game_name(t->mode), agar_kind_name(NULL, t->mode, t->item, way));
    else if (t->mode == LEARN_FIND && t->item == AGAR_FIND_KINDS - 1) snprintf(out, 48, "Praxis: everything");
    else {
        int thing = t->mode == LEARN_FIND || t->mode == LEARN_SEEK ? TO_FIND : t->mode == LEARN_NAME ? TO_NAME : t->mode == LEARN_BUILD ? TO_BUILD : t->mode == LEARN_HEAR ? TO_HEAR : TO_PLAY;
        if (t->mode == LEARN_GAME && t->item == ABOUT_PROGRESSIONS) name = "Land on it"; else agar_on_map(thing, t->item, NULL, NULL, &name);
        if (thing == TO_PLAY) snprintf(out, 48, "%s", name); else snprintf(out, 48, "%s: %s", agar_thing(thing, NULL), name);
    }
}

void agar_day_name(const agar_learn *l, char out[64]) {
    if (l->day == AGAR_TODAY + 1) snprintf(out, 64, "Today");
    else if (l->day) snprintf(out, 64, "%s, day %d", COURSES[(l->day - 1) / AGAR_DAYS].name, (l->day - 1) % AGAR_DAYS + 1);
    else out[0] = 0;
}

void agar_day_line(const agar_learn *l, char out[96]) {
    const agar_task *t = &l->plan[l->task % AGAR_TASKS];
    if (l->race == RACE_OVER) snprintf(out, 96, "The time is over");
    else if (l->race) snprintf(out, 96, "60 seconds: %d right. Best: %d", l->score, l->race_best);
    else if (l->mode == LEARN_PAGE) snprintf(out, 96, "Part %d of %d. Next goes on", l->task + 1, l->tasks);
    else snprintf(out, 96, "Part %d of %d, %s %d of %d", l->task + 1, l->tasks, l->mode == LEARN_FADE ? "time" : l->mode == LEARN_ECHO ? "phrase" : "question", clamp(l->turns + 1, 1, t->goal), t->goal);
}

// ---------------------------------------------------------------- the page

static agar_field *add(agar_field *out, int *count, int key, int wide, uint8_t color, int mode, int item, const char *name) {
    agar_field *f = &out[(*count)++];
    memset(f, 0, sizeof *f);
    *f = (agar_field){.key = (uint8_t)key, .wide = (uint8_t)wide, .high = 1, .color = color, .mode = (uint8_t)mode, .item = (uint8_t)item};
    snprintf(f->name, sizeof f->name, "%s", name);
    return f;
}

int agar_train_fields(const agar_song *s, const agar_memory *m, agar_field out[AGAR_FIELDS]) {
    static const struct { uint8_t kind; const char *name; } RACES[5] = {{0, "notes"}, {1, "intervals"}, {4, "chords"}, {3, "keys"}, {6, "all"}};
    int count = 0;
    (void)s;
    for (int k = 0; k < AGAR_COURSES; k++) for (int day = 0, next = agar_next_day(m, k); day < AGAR_DAYS; day++) {
        char number[4];
        snprintf(number, sizeof number, "%d", (day + 1) % 100);
        bool done = m->days[k] >> day & 1;
        agar_field *f = add(out, &count, k * 16 + day, 1, AGAR_COLOR(COURSES[k].hue, done ? 6 : day == next ? 4 : 1), LEARN_DAY, k * AGAR_DAYS + day, number);
        snprintf(f->label[0], sizeof f->label[0], "%s", number);
        if (done) snprintf(f->about, sizeof f->about, "Done");
    }
    int parts = m->today.date == m->date ? __builtin_popcount(m->today.over) : 0;
    bool done = m->today.count && parts == m->today.count;
    agar_field *f = add(out, &count, 80, 4, AGAR_COLOR(3, done ? 7 : 5), LEARN_DAY, AGAR_TODAY, "Today");
    snprintf(f->label[0], sizeof f->label[0], "Today");
    if (done) snprintf(f->about, sizeof f->about, "Done. Tap for one more");
    else if (parts) snprintf(f->about, sizeof f->about, "%d of %d parts done", parts, m->today.count);
    else snprintf(f->about, sizeof f->about, "About ten minutes");
    f = add(out, &count, 84, 2, AGAR_COLOR(9, 4), LEARN_FIND, AGAR_FIND_KINDS - 1, "Mixed");
    snprintf(f->label[0], sizeof f->label[0], "Mixed");
    for (int i = 0; i < COUNT(RACES); i++) {
        char name[40];
        snprintf(name, sizeof name, "Race: %s", RACES[i].name);
        f = add(out, &count, 86 + 2 * i, 2, AGAR_COLOR(1, 4), LEARN_RACE, RACES[i].kind, name);
        snprintf(f->label[0], sizeof f->label[0], "Race");
        snprintf(f->label[1], sizeof f->label[1], "%s", RACES[i].name);
        if (m->race[RACES[i].kind]) snprintf(f->about, sizeof f->about, "Best: %d", m->race[RACES[i].kind]);
    }
    return count;
}

void agar_train_view(const agar_song *s, uint32_t now, agar_cell out[LEARN_KEYS]) {
    const agar_learn *l = &s->learn;
    if (l->race == RACE_OVER) {  // a light for each right one. Row 6 is once more
        for (int k = 0; k < 80; k++) agar_put_cell(&out[k], k < l->score ? AGAR_COLOR(6, 6) : 0, "", "");
        for (int x = 0; x < 16; x++) agar_put_cell(&out[80 + x], AGAR_COLOR(1, 4), x ? "" : "Again", "");
        return;
    }
    if (l->race) {  // the time, a light for every 16th of it
        int gone = l->race == RACE_ON ? (int)(now - l->from_ms) : 0;
        double left = 16 - 16. * (gone < 0 ? 0 : gone) / AGAR_RACE_MS;
        for (int x = 0; x < 16; x++) agar_put_cell(&out[80 + x], x >= left ? AGAR_COLOR(0, 1) : AGAR_COLOR(left < 3 ? 1 : 6, 5), "", "");
        return;
    }
    if (!agar_exercise(l->mode)) return;
    for (int i = 0; i < 12; i++) {  // the parts, in place of the levels
        char number[4];
        snprintf(number, sizeof number, "%d", i + 1);
        bool over = l->over >> i & 1, here = i == l->task;
        agar_put_cell(&out[80 + i], i >= l->tasks ? 0 : here ? l->between && now / 340 % 2 ? WHITE : AGAR_COLOR(3, 7) : AGAR_COLOR(over ? 6 : 3, over ? 5 : 1), i < l->tasks ? number : "", "");
    }
}
