// The map of the Petri mode: eight subjects across, two keys each, and six things to do with them, one per row. It also
// knows how far you are, and what else there is on the subject that is open. Only looks things up: any thread.
#include "practice.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define COUNT(a) (int)(sizeof(a) / sizeof *(a))
static int clamp(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }

// ---------------------------------------------------------------- what there is

static const struct { const char *name, *label; uint8_t hue; } SUBJECTS[AGAR_SUBJECTS] = {
    {"Notes", "Notes", 0}, {"Intervals", "Intervals", 9}, {"Scales", "Scales", 2}, {"Keys", "Keys", 3},
    {"Chords", "Chords", 14}, {"Progressions", "Progress.", 12}, {"Solos", "Solos", 10}, {"Rhythm", "Rhythm", 5}};
static const struct { const char *name, *about; } THINGS[AGAR_THINGS] = {
    {"Theōria", "Short pages with examples to play"},
    {"Praxis", "Petri asks for a note, you press it"},
    {"Onomazein", "Keys or written notes, you say what they are"},
    {"Synthesis", "You play all of its notes yourself"},
    {"Akroāsthai", "Petri plays something, you say what it was"},
    {"Paizein", "Games in time, or against the clock"}};
// What is built so far. The other places on the map stay dark.
static const struct { uint8_t thing, subject, mode, item; const char *name; } PLACES[] = {
    {TO_READ, ABOUT_NOTES, LEARN_LIST, LIST_PAGES + ABOUT_NOTES, "Names, the staff"}, {TO_READ, ABOUT_INTERVALS, LEARN_LIST, LIST_PAGES + ABOUT_INTERVALS, "Steps, 3rds, 5ths"}, {TO_READ, ABOUT_SCALES, LEARN_LIST, LIST_PAGES + ABOUT_SCALES, "Major, minor"},
    {TO_READ, ABOUT_KEYS, LEARN_LIST, LIST_PAGES + ABOUT_KEYS, "The circle"}, {TO_READ, ABOUT_CHORDS, LEARN_LIST, LIST_PAGES + ABOUT_CHORDS, "Triads, 7ths"},
    {TO_READ, ABOUT_PROGRESSIONS, LEARN_LIST, LIST_PAGES + ABOUT_PROGRESSIONS, "Numerals"}, {TO_READ, ABOUT_SOLOS, LEARN_LIST, LIST_PAGES + ABOUT_SOLOS, "Modes, blues"},
    {TO_READ, ABOUT_RHYTHM, LEARN_LIST, LIST_PAGES + ABOUT_RHYTHM, "Meter, the paper"},
    {TO_FIND, ABOUT_NOTES, LEARN_FIND, ABOUT_NOTES, "Find F#"}, {TO_FIND, ABOUT_INTERVALS, LEARN_FIND, ABOUT_INTERVALS, "Find a 5th"}, {TO_FIND, ABOUT_SCALES, LEARN_FIND, ABOUT_SCALES, "Find the 4th note"},
    {TO_FIND, ABOUT_KEYS, LEARN_FIND, ABOUT_KEYS, "Which has 3 sharps?"}, {TO_FIND, ABOUT_CHORDS, LEARN_FIND, ABOUT_CHORDS, "Find the 3rd"}, {TO_FIND, ABOUT_PROGRESSIONS, LEARN_FIND, ABOUT_PROGRESSIONS, "Find ii"},
    {TO_FIND, ABOUT_SOLOS, LEARN_SEEK, ABOUT_SOLOS, "What makes it Dorian?"}, {TO_FIND, ABOUT_RHYTHM, LEARN_SEEK, ABOUT_RHYTHM, "Find 2&"},
    {TO_NAME, ABOUT_NOTES, LEARN_NAME, ABOUT_NOTES, "This note"}, {TO_NAME, ABOUT_INTERVALS, LEARN_NAME, ABOUT_INTERVALS, "This interval"}, {TO_NAME, ABOUT_SCALES, LEARN_NAME, ABOUT_SCALES, "This scale"}, {TO_NAME, ABOUT_KEYS, LEARN_NAME, ABOUT_KEYS, "This key"},
    {TO_NAME, ABOUT_CHORDS, LEARN_NAME, ABOUT_CHORDS, "This chord"}, {TO_NAME, ABOUT_PROGRESSIONS, LEARN_NAME, ABOUT_PROGRESSIONS, "This numeral"}, {TO_NAME, ABOUT_SOLOS, LEARN_NAME, ABOUT_SOLOS, "This mode"}, {TO_NAME, ABOUT_RHYTHM, LEARN_NAME, ABOUT_RHYTHM, "This rhythm"},
    {TO_BUILD, ABOUT_NOTES, LEARN_BUILD, ABOUT_NOTES, "Play F# A D"}, {TO_BUILD, ABOUT_INTERVALS, LEARN_BUILD, ABOUT_INTERVALS, "A 6th up"}, {TO_BUILD, ABOUT_SCALES, LEARN_BUILD, ABOUT_SCALES, "Bb major"}, {TO_BUILD, ABOUT_KEYS, LEARN_BUILD, ABOUT_KEYS, "Its sharps"},
    {TO_BUILD, ABOUT_CHORDS, LEARN_BUILD, ABOUT_CHORDS, "F#m7"}, {TO_BUILD, ABOUT_PROGRESSIONS, LEARN_BUILD, ABOUT_PROGRESSIONS, "ii V I"}, {TO_BUILD, ABOUT_SOLOS, LEARN_BUILD, ABOUT_SOLOS, "D Dorian"}, {TO_BUILD, ABOUT_RHYTHM, LEARN_BUILD, ABOUT_RHYTHM, "Tap 1 2& 4"},
    {TO_HEAR, ABOUT_NOTES, LEARN_HEAR, ABOUT_NOTES, "Which note?"}, {TO_HEAR, ABOUT_INTERVALS, LEARN_HEAR, ABOUT_INTERVALS, "Which interval?"}, {TO_HEAR, ABOUT_SCALES, LEARN_HEAR, ABOUT_SCALES, "Which scale?"},
    {TO_HEAR, ABOUT_KEYS, LEARN_HEAR, ABOUT_KEYS, "Major or minor?"}, {TO_HEAR, ABOUT_CHORDS, LEARN_HEAR, ABOUT_CHORDS, "Which chord?"}, {TO_HEAR, ABOUT_PROGRESSIONS, LEARN_HEAR, ABOUT_PROGRESSIONS, "Which chords?"},
    {TO_HEAR, ABOUT_SOLOS, LEARN_HEAR, ABOUT_SOLOS, "Which mode?"}, {TO_HEAR, ABOUT_RHYTHM, LEARN_HEAR, ABOUT_RHYTHM, "Which rhythm?"},
    {TO_PLAY, ABOUT_NOTES, LEARN_GAME, ABOUT_NOTES, "Catch"}, {TO_PLAY, ABOUT_INTERVALS, LEARN_GAME, ABOUT_INTERVALS, "Closest"}, {TO_PLAY, ABOUT_SCALES, LEARN_LIST, LIST_FADE, "Fade"}, {TO_PLAY, ABOUT_KEYS, LEARN_GAME, ABOUT_KEYS, "Round the circle"},
    {TO_PLAY, ABOUT_CHORDS, LEARN_GAME, ABOUT_CHORDS, "Pairs"}, {TO_PLAY, ABOUT_PROGRESSIONS, LEARN_LIST, LIST_CHORDS, "Follow, land on it"}, {TO_PLAY, ABOUT_SOLOS, LEARN_LIST, LIST_ECHO, "Echo"}, {TO_PLAY, ABOUT_RHYTHM, LEARN_GAME, ABOUT_RHYTHM, "Tap it back"}};

static int subject_of(int chapter) {  // Chords of a key are read with the progressions, the paper with the rhythms
    static const uint8_t OF[10] = {ABOUT_INTERVALS, ABOUT_SCALES, ABOUT_KEYS, ABOUT_CHORDS, ABOUT_PROGRESSIONS, ABOUT_PROGRESSIONS, ABOUT_SOLOS, ABOUT_RHYTHM, ABOUT_RHYTHM, ABOUT_NOTES};
    return OF[clamp(chapter, 0, 9)];
}

const char *agar_subject(int subject) { return subject >= 0 && subject < AGAR_SUBJECTS ? SUBJECTS[subject].name : "Everything"; }
int agar_subject_hue(int subject) { return subject >= 0 && subject < AGAR_SUBJECTS ? SUBJECTS[subject].hue : 9; }
const char *agar_thing(int thing, const char **about) {
    thing = clamp(thing, 0, AGAR_THINGS - 1);
    if (about) *about = THINGS[thing].about;
    return THINGS[thing].name;
}
bool agar_on_map(int thing, int subject, int *mode, int *item, const char **name) {
    for (int i = 0; i < COUNT(PLACES); i++) {
        if (PLACES[i].thing != thing || PLACES[i].subject != subject) continue;
        if (mode) *mode = PLACES[i].mode;
        if (item) *item = PLACES[i].item;
        if (name) *name = PLACES[i].name;
        return true;
    }
    return false;
}

int agar_learn_subject(const agar_learn *l) {
    switch (l->mode) {
        case LEARN_LIST: return l->kind == LIST_TRAIN ? ABOUT_EVERYTHING : l->kind == LIST_CHORDS ? ABOUT_PROGRESSIONS : l->kind == LIST_FADE ? ABOUT_SCALES : l->kind == LIST_ECHO ? ABOUT_SOLOS : l->kind >= LIST_PAGES ? l->kind - LIST_PAGES : ABOUT_EVERYTHING;
        case LEARN_PAGE: return subject_of(agar_page_chapter(l->item));
        case LEARN_FADE: return ABOUT_SCALES;
        case LEARN_ECHO: return ABOUT_SOLOS;
        case LEARN_FOLLOW: return ABOUT_PROGRESSIONS;
        case LEARN_FIND: case LEARN_HEAR: case LEARN_NAME: case LEARN_BUILD: case LEARN_GAME: case LEARN_SEEK: return l->kind;
        default: return ABOUT_EVERYTHING;
    }
}
int agar_learn_hue(const agar_learn *l) { return agar_subject_hue(agar_learn_subject(l)); }

// ---------------------------------------------------------------- how far you are

static int known(const agar_memory *m, int first, int count) {  // three times right in a row is known
    int all = 0;
    for (int i = 0; i < count; i++) all += m->item[first + i].run > 3 ? 3 : m->item[first + i].run;
    return all * 100 / (3 * count);
}
int agar_progress(const agar_memory *m, int thing, int subject) {
    if (thing == TO_READ) {
        int all = 0, read = 0;
        for (int p = 0; p < agar_pages(); p++) if (subject_of(agar_page_chapter(p)) == subject) { all++; read += m->read[p / 32] >> p % 32 & 1; }
        return all ? read * 100 / all : 0;
    }
    if (thing == TO_FIND) switch (subject) {
        case ABOUT_NOTES: return known(m, MEM_NOTE, 12);
        case ABOUT_INTERVALS: return known(m, MEM_INTERVAL, 11);
        case ABOUT_SCALES: return known(m, MEM_NAME + 1, 6);
        case ABOUT_KEYS: return (known(m, MEM_MAJOR, 12) + known(m, MEM_MINOR, 12)) / 2;
        case ABOUT_CHORDS: return (known(m, MEM_INTERVAL + 2, 2) + known(m, MEM_INTERVAL + 6, 1) + known(m, MEM_INTERVAL + 9, 2)) / 3;
        case ABOUT_PROGRESSIONS: return known(m, MEM_NUMERAL + 1, 6);
        default: return 0;
    }
    int mode = 0, item;
    if (!agar_on_map(thing, subject, &mode, &item, NULL)) return 0;
    if (agar_exercise(mode)) return clamp((m->rank[mode - LEARN_HEAR][subject].reached - 1) * 100 / agar_levels(mode, subject), 0, 100);
    if (thing != TO_PLAY) return 0;
    if (subject == ABOUT_PROGRESSIONS) return (clamp(m->follow_best, 0, 100) + clamp((m->rank[LEARN_GAME - LEARN_HEAR][subject].reached - 1) * 100 / agar_levels(LEARN_GAME, subject), 0, 100)) / 2;
    if (subject == ABOUT_SOLOS) return clamp(m->echo_best * 100 / 8, 0, 100);
    int keys = 0;  // of the circle, played in the dark in any scale
    for (int k = 0; k < 12; k++) for (int i = 0; i < MEM_SCALES; i++) if (m->in_dark[i][k]) { keys++; break; }
    return keys * 100 / 12;
}

// ---------------------------------------------------------------- the lists, as fields of keys

static agar_field *add(agar_field *out, int *count, int key, int wide, int hue, int level, int mode, int item, const char *name) {
    agar_field *f = &out[(*count)++];
    memset(f, 0, sizeof *f);
    *f = (agar_field){.key = (uint8_t)key, .wide = (uint8_t)wide, .high = 1, .color = AGAR_COLOR(hue, level), .mode = (uint8_t)mode, .item = (uint8_t)item};
    snprintf(f->name, sizeof f->name, "%s", name);
    return f;
}

int agar_list_fields(const agar_song *s, const agar_memory *m, agar_field out[AGAR_FIELDS]) {
    const agar_learn *l = &s->learn;
    int count = 0;
    if (l->kind == LIST_TRAIN) return agar_train_fields(s, m, out);
    if (l->kind == LIST_CHORDS) {
        for (int i = 0; i < AGAR_KINDS; i++) {
            char name[40];
            agar_field *f = add(out, &count, i * 2, 2, agar_subject_hue(ABOUT_PROGRESSIONS), 4, LEARN_FOLLOW, i, agar_kind_name(s, LEARN_FOLLOW, i, name));
            snprintf(f->label[0], sizeof f->label[0], "Follow");
            snprintf(f->label[1], sizeof f->label[1], "%d", i + 1);
        }
        agar_field *f = add(out, &count, 48, 4, 5, 4, LEARN_GAME, ABOUT_PROGRESSIONS, "Land on it");
        snprintf(f->label[0], sizeof f->label[0], "Land on it");
        snprintf(f->about, sizeof f->about, "Level %d of %d", clamp(m->rank[LEARN_GAME - LEARN_HEAR][ABOUT_PROGRESSIONS].level, 1, AGAR_LEVELS), agar_levels(LEARN_GAME, ABOUT_PROGRESSIONS));
        return count;
    }
    if (l->kind == LIST_FADE || l->kind == LIST_ECHO) {
        int mode = l->kind == LIST_FADE ? LEARN_FADE : LEARN_ECHO;
        for (int i = 0; i < AGAR_WAYS; i++) {
            char name[40];
            agar_field *f = add(out, &count, i * 2, 2, agar_subject_hue(mode == LEARN_FADE ? ABOUT_SCALES : ABOUT_SOLOS), 4, mode, i, agar_kind_name(s, mode, i, name));
            snprintf(f->label[0], sizeof f->label[0], "%s", mode == LEARN_FADE ? "Fade" : "Echo");
            snprintf(f->label[1], sizeof f->label[1], "%d", i + 1);
        }
        return count;
    }
    if (l->kind >= LIST_PAGES) {
        int row = 0;
        for (int c = 0; c < agar_chapters(); c++) {  // a row for each chapter
            if (subject_of(c) != l->kind - LIST_PAGES) continue;
            const agar_chapter *q = agar_chapter_at(c);
            for (int i = 0; i < q->count; i++) {
                int p = q->first + i;
                bool read = m->read[p / 32] >> p % 32 & 1;
                agar_field *f = add(out, &count, row * 32 + i * 2, 2, row ? 8 : agar_subject_hue(l->kind - LIST_PAGES), read ? 6 : 3, LEARN_PAGE, p, agar_page_title(p));
                snprintf(f->label[0], sizeof f->label[0], "%s", agar_page_label(p));
                if (read) snprintf(f->about, sizeof f->about, "Read");
            }
            row++;
        }
        return count;
    }
    for (int i = 0; i < COUNT(PLACES); i++) {  // the further you are, the brighter: first the left key, then the right one
        int x = PLACES[i].subject;
        agar_field *f = add(out, &count, PLACES[i].thing * 16 + x * 2, 2, SUBJECTS[x].hue, 3, PLACES[i].mode, PLACES[i].item, PLACES[i].name);
        snprintf(f->label[0], sizeof f->label[0], "%s", THINGS[PLACES[i].thing].name);
        snprintf(f->label[1], sizeof f->label[1], "%s", SUBJECTS[x].label);
        int far = agar_progress(m, PLACES[i].thing, x);
        int mode = PLACES[i].mode;
        if (agar_exercise(mode)) snprintf(f->about, sizeof f->about, far == 100 ? "All levels done" : "Level %d of %d", clamp(m->rank[mode - LEARN_HEAR][x].level, 1, AGAR_LEVELS), agar_levels(mode, x));
        else if (far) snprintf(f->about, sizeof f->about, PLACES[i].thing == TO_READ ? "%d%% read" : "%d%%", far);
    }
    return count;
}

// ---------------------------------------------------------------- what else there is on this subject

static agar_line *say(agar_line *out, int *count, int what, int hue, int mode, int item, const char *name) {
    if (*count == AGAR_LINES) return &out[AGAR_LINES - 1];
    agar_line *q = &out[(*count)++];
    memset(q, 0, sizeof *q);
    *q = (agar_line){.what = (uint8_t)what, .hue = (uint8_t)hue, .mode = (uint8_t)mode, .item = (uint8_t)item};
    snprintf(q->name, sizeof q->name, "%s", name);
    return q;
}

int agar_learn_lines(const agar_song *s, agar_line out[AGAR_LINES]) {
    const agar_learn *l = &s->learn;
    int count = 0, subject = agar_learn_subject(l), hue = agar_subject_hue(subject), chapters = 0;
    say(out, &count, LINE_MAP, 9, LEARN_LIST, LIST_MAP, "Map");
    say(out, &count, LINE_MAP, 9, LEARN_LIST, LIST_TRAIN, "Train");
    if (subject == ABOUT_EVERYTHING) {  // the same thing on every subject
        for (int x = 0; x < AGAR_SUBJECTS; x++) {
            int mode, item;
            if (agar_on_map(TO_FIND, x, &mode, &item, NULL)) say(out, &count, LINE_THING, SUBJECTS[x].hue, mode, item, SUBJECTS[x].name);
        }
        return count;
    }
    say(out, &count, LINE_HEADING, hue, 0, 0, SUBJECTS[subject].name);
    for (int t = TO_FIND; t < AGAR_THINGS; t++) {
        int mode, item;
        const char *name;
        if (!agar_on_map(t, subject, &mode, &item, &name)) continue;
        bool list = mode == LEARN_LIST;
        agar_line *q = say(out, &count, LINE_THING, hue, mode, item, name);
        if (agar_exercise(mode) && t != TO_PLAY) snprintf(q->name, sizeof q->name, "%s: %s", THINGS[t].name, name);
        q->here = list ? (item == LIST_CHORDS && l->mode == LEARN_GAME && l->kind == ABOUT_PROGRESSIONS) || l->mode == (item == LIST_FADE ? LEARN_FADE : item == LIST_ECHO ? LEARN_ECHO : LEARN_FOLLOW) : l->mode == mode;
    }
    for (int c = 0; c < agar_chapters(); c++) chapters += subject_of(c) == subject;
    for (int c = 0; c < agar_chapters(); c++) {
        if (subject_of(c) != subject) continue;
        const agar_chapter *q = agar_chapter_at(c);
        say(out, &count, LINE_HEADING, hue, 0, 0, chapters > 1 ? q->name : "Theōria");
        for (int i = 0; i < q->count; i++) say(out, &count, LINE_PAGE, hue, LEARN_PAGE, q->first + i, agar_page_title(q->first + i))->here = l->mode == LEARN_PAGE && l->item == q->first + i;
    }
    return count;
}
