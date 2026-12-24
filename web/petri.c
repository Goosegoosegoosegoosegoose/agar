// Petri in the browser: the same core as in the plugin, compiled to WebAssembly. This file is what the plugin's Objective-C
// is on the iPad: it passes on the touches and the time, and hands out what there is to draw and to play. web/petri.js
// does the rest. One thread, so nobody waits for anybody here either.
#include "../core/window.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OUT(name) __attribute__((export_name(#name))) name
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

static agar_core *c;
static agar_window window_;
static agar_biblion roll = {.aligned = true};
static agar_song song;
static agar_cell cells[AGAR_KEYS];
static agar_picture picture[2];
static agar_mark mark[2][AGAR_SHAPES];
static int marks[2], shown, shown_marks;
static double room[4], playhead[3];

// ---------------------------------------------------------------- notes

typedef struct { uint32_t frame; uint8_t cable, b[3]; int8_t track; } event;  // track: whose it is, -1 for all
#define EVENTS 8192
static event events[EVENTS];
static int event_count;
static void emit(void *x, uint32_t frame, int cable, const uint8_t b[3]) {
    (void)x;
    if (event_count < EVENTS) events[event_count++] = (event){frame, (uint8_t)cable, {b[0], b[1], b[2]}, (int8_t)c->from};
}
event *OUT(web_events)(void) { return events; }
int OUT(web_render)(int frames, double rate, double tempo) {  // returns how many events there are
    event_count = 0;
    agar_render(c, (uint32_t)frames, rate, tempo, 0, false, emit, NULL);
    return event_count;
}
int OUT(web_silence)(void) {
    event_count = 0;
    agar_silence(c, emit, NULL);
    return event_count;
}
void OUT(web_instrument)(int frame, int a, int b, int d) { agar_instrument(c, (uint32_t)frame, (const uint8_t[3]){(uint8_t)a, (uint8_t)b, (uint8_t)d}); }

// ---------------------------------------------------------------- the window

void OUT(web_init)(void) {
    c = calloc(1, sizeof *c);
    agar_init(c);
    atomic_store(&c->plays, AGAR_PLAYS_ALL);
    agar_biblion_init(&roll);
    agar_window_init(&window_, &roll);
}

// 1: the picture is another one, 2: the roll is, 4: the lights are
int OUT(web_look)(double width, double height, double time) {
    agar_cell now[AGAR_KEYS];
    int what = 0, next = !shown;
    memset(now, 0, sizeof now);
    agar_look(c, &song);
    agar_show(c, &song, now);
    if (memcmp(now, cells, sizeof now)) what |= 4;
    memcpy(cells, now, sizeof now);
    agar_window_show(&window_, c, &song, cells, width, height, time);
    agar_window_room(&window_, room);
    agar_picture *p = &picture[next], *q = &picture[shown];
    memset(p, 0, sizeof *p);
    agar_window_draw(&window_, c, p);
    if (memcmp(p, q, sizeof *p)) { shown = next; what |= 1; }
    playhead[0] = -1;
    if (window_.page == PAGE_ROLL) {
        next = !shown_marks;
        agar_biblion_wait(&roll, c, time);
        agar_biblion_show(&roll, c, &song, room[2], room[3], time);
        memset(mark[next], 0, sizeof mark[next]);
        marks[next] = agar_biblion_shapes(&roll, c, mark[next]);
        if (marks[next] != marks[shown_marks] || memcmp(mark[next], mark[shown_marks], (size_t)marks[next] * sizeof(agar_mark))) { shown_marks = next; what |= 2; }
        playhead[0] = agar_biblion_playhead(&roll, c, &playhead[1], &playhead[2]);
    }
    return what;
}
void OUT(web_finger)(int phase, int finger, double x, double y, double time) { agar_window_finger(&window_, c, phase, finger, x, y, time); }
void OUT(web_roll_finger)(int phase, int finger, double x, double y, double time) { agar_biblion_finger(&roll, c, phase, finger, x, y, time); }
void OUT(web_roll_wheel)(double dx, double dy) { roll.x += dx; roll.y += dy; roll.speed_x = roll.speed_y = 0; }
void OUT(web_key)(int key, int is_down) { agar_key(&c->from_screen, key, is_down != 0); }
void OUT(web_do)(int command, int value) { agar_do(&c->from_screen, command, value); }
void OUT(web_tab)(int tab) { agar_window_tab(&window_, c, tab); }
int OUT(web_page)(void) { return window_.page; }
int OUT(web_help)(void) { return song.help; }
int OUT(web_recording)(void) { return song.recording; }
int OUT(web_track)(void) { return song.cur; }
int OUT(web_running)(void) { return atomic_load(&c->running); }
double *OUT(web_room)(void) { return room; }
double *OUT(web_playhead)(void) { return playhead; }
agar_cell *OUT(web_cells)(void) { return cells; }
int OUT(web_marks)(void) { return marks[shown_marks]; }
agar_mark *OUT(web_mark)(void) { return mark[shown_marks]; }
int OUT(web_inks)(void) { return picture[shown].count; }
agar_ink *OUT(web_ink)(void) { return picture[shown].ink; }
float *OUT(web_points)(void) { return picture[shown].point[0]; }
int OUT(web_color)(int color) { uint8_t rgb[3]; agar_color_rgb((uint8_t)color, rgb); return rgb[0] << 16 | rgb[1] << 8 | rgb[2]; }
int OUT(web_channel)(int track) { return song.p.t[track].v[AP_CHANNEL]; }
int OUT(web_mpe)(int track) { return song.p.t[track].mpe; }
int16_t *OUT(web_sounds)(void) {  // of every track: its sound, Harmonics to Level, its channel
    static int16_t out[AGAR_TRACKS][AGAR_SETTINGS + 2];
    static agar_song now;  // the newest: this one matters while the page isn't drawn too
    agar_read(c, &now);
    for (int i = 0; i < AGAR_TRACKS; i++) {
        for (int k = 0; k <= AGAR_SETTINGS; k++) out[i][k] = now.p.t[i].v[AP_SOUND + k];
        out[i][AGAR_SETTINGS + 1] = now.p.t[i].v[AP_CHANNEL];
    }
    return out[0];
}
const char *OUT(web_chord)(int value) { return agar_chord_name(value); }

// Where everything is in memory, so the page never has to know the structs.
int *OUT(web_offsets)(void) {
#define AT(what, part) (int)offsetof(what, part)
    static int at[] = {
        sizeof(agar_ink), AT(agar_ink, kind), AT(agar_ink, font), AT(agar_ink, align), AT(agar_ink, lines), AT(agar_ink, x), AT(agar_ink, round), AT(agar_ink, fill), AT(agar_ink, size), AT(agar_ink, first), AT(agar_ink, text),
        sizeof(agar_mark), AT(agar_mark, x), AT(agar_mark, fill), AT(agar_mark, size), AT(agar_mark, text),
        sizeof(agar_cell), AT(agar_cell, color), AT(agar_cell, label), AT(agar_cell, under),
        sizeof(event), AT(event, frame), AT(event, cable), AT(event, b), AT(event, track)};
    return at;
}

// ---------------------------------------------------------------- songs, and what the games remember

static char *text;
static int text_size;
char *OUT(web_text)(int size) {  // room for a text of the page's
    if (size > text_size) text = realloc(text, (size_t)(text_size = size));
    return text;
}
int OUT(web_store)(void) {
    int length = -1;
    for (int size = 1 << 18; length < 0 && size <= 1 << 25; size <<= 1) length = agar_store(c, web_text(size), text_size);
    return length;
}
int OUT(web_restore)(int length) { return agar_restore(c, text, length); }
int OUT(web_memory)(void) { return agar_memory_save(c, web_text(1 << 16), text_size); }
int OUT(web_memory_back)(int length) { return agar_memory_load(c, text, length); }
int OUT(web_memory_changes)(void) { return (int)agar_memory_changes(c); }

// ---------------------------------------------------------------- the grid

static uint8_t lights[(AGAR_KEYS + 4) * 3];  // every key, then SHOW
static int light_count;
static void light(void *x, const uint8_t b[3]) { (void)x; if (light_count + 3 <= (int)sizeof lights) { memcpy(lights + light_count, b, 3); light_count += 3; } }
uint8_t *OUT(web_light_bytes)(void) { return lights; }
int OUT(web_lights)(void) { light_count = 0; agar_lights(c, cells, light, NULL); return light_count; }
void OUT(web_grid_hello)(int hello) { atomic_store(&c->old_script, (hello & 63) < 2); agar_lights_forget(c); }
void OUT(web_grid_gone)(void) { atomic_store(&c->let_go, 1); }
void OUT(web_grid_key)(int a, int b, int d) { agar_key_message(c, &c->from_link, (const uint8_t[3]){(uint8_t)a, (uint8_t)b, (uint8_t)d}); }

// ---------------------------------------------------------------- an instrument whose pads have lights

static agar_pads pads;
static uint8_t pad_bytes[8 * 26 * 6 + 256];
static int pad_count;
static void to_pads(void *x, const uint8_t b[3]) { (void)x; if (pad_count + 3 <= (int)sizeof pad_bytes) { memcpy(pad_bytes + pad_count, b, 3); pad_count += 3; } }
uint8_t *OUT(web_pad_bytes)(void) { return pad_bytes; }
int OUT(web_pads)(void) { return atomic_load(&c->pads); }  // 0 no instrument, 1 there is one, 2 its pads are lit up
void OUT(web_pads_there)(int there) { atomic_store(&c->pads, there); }
void OUT(web_pads_start)(void) { agar_pads_start(&pads); }
int OUT(web_pads_stop)(void) { pad_count = 0; agar_pads_stop(&pads, to_pads, NULL); return pad_count; }  // these return how many bytes there are to send
int OUT(web_pads_ask)(double now) { pad_count = 0; agar_pads_ask(&pads, now, true, to_pads, NULL); return pad_count; }
int OUT(web_pads_paint)(void) {
    static agar_pad_colors want;
    static agar_cell calm[AGAR_KEYS];
    pad_count = 0;
    if (!pads.shows) return 0;
    agar_view(c, &song, calm);  // they show notes, and don't flash
    agar_pads_want(c, &song, calm, &want);
    agar_pads_paint(&pads, &want, to_pads, NULL);
    return pad_count;
}
int OUT(web_pads_heard)(int a, int b, int d, double now) {  // true if it was an answer, and no music
    const uint8_t m[3] = {(uint8_t)a, (uint8_t)b, (uint8_t)d};
    agar_pads_heard(&pads, m, now);
    return pads.shows && agar_pads_answer(m);
}
int OUT(web_pads_bend)(void) { return agar_pads_apart(&pads) ? agar_pads_bend(&pads) : 0; }  // 0: the instrument has one channel for all notes
agar_pad_colors *OUT(web_pads_want)(void) { static agar_pad_colors want; agar_pads_want(c, &song, cells, &want); return &want; }  // for the tests

// ---------------------------------------------------------------- words, as JSON

static char json[1 << 17];
static int at;
static void raw(const char *s) { while (*s && at < (int)sizeof json - 8) json[at++] = *s++; json[at] = 0; }
static void num(int n) { char b[16]; snprintf(b, sizeof b, "%d", n); raw(b); }
static void str(const char *s) {
    raw("\"");
    for (; *s && at < (int)sizeof json - 8; s++) {
        if (*s == '"' || *s == '\\') json[at++] = '\\';
        if (*s == '\n') { raw("\\n"); continue; }
        json[at++] = *s;
    }
    raw("\"");
}
static void key(const char *name) { if (json[at - 1] != '{') raw(","); str(name); raw(":"); }
static void next(void) { if (json[at - 1] != '[') raw(","); }
static void put(const char *name, const char *s) { key(name); str(s); }
static void set(const char *name, int n) { key(name); num(n); }

const char *OUT(web_words)(void) {  // the title, or the card that takes its place for a while, and the tabs
    agar_head head;
    const char *names[4];
    unsigned lit = 0;
    int count = agar_window_tabs(&window_, names, &lit);
    at = 0;
    raw("{");
    agar_headline(c, &song, &head);
    set("kind", head.kind);
    set("hue", head.hue);
    set("number", (int)song.answer.number);  // the same words again are another answer
    put("title", head.what);
    put("detail", head.where);
    set("lit", (int)lit);
    key("tabs"); raw("[");
    for (int i = 0; i < count; i++) { next(); str(names[i]); }
    raw("]}");
    return json;
}

const char *OUT(web_sound_list)(void) {
    at = 0;
    raw("[");
    for (int i = 0; i < AGAR_SOUNDS; i++) {
        next(); raw("{");
        put("name", agar_sound_name(AGAR_PLAYS_ALL, i));
        set("model", AGAR_SOUND[i].model);
        key("settings"); raw("[");
        for (int k = 0; k < AGAR_SETTINGS; k++) { const char *is = agar_shape_here(i, k) ? agar_shape_words(i, k) : NULL; next(); str(is ? is : ""); }
        raw("]}");
    }
    raw("]");
    return json;
}

const char *OUT(web_index)(void) {  // every game and every page of Learn
    at = 0;
    raw("{"); key("games"); raw("[");
    for (int i = 0; i < AGAR_GAMES; i++) { next(); raw("{"); put("name", agar_game_name(LEARN_FADE + i)); set("mode", LEARN_FADE + i); set("hue", agar_game_hue(LEARN_FADE + i)); raw("}"); }
    raw("]"); key("chapters"); raw("[");
    for (int i = 0; i < agar_chapters(); i++) {
        const agar_chapter *q = agar_chapter_at(i);
        next(); raw("{"); put("name", q->name); set("hue", q->hue); set("first", q->first); key("pages"); raw("[");
        for (int k = 0; k < q->count; k++) { next(); str(agar_page_title(q->first + k)); }
        raw("]}");
    }
    raw("]}");
    return json;
}

static void degrees(const agar_lesson *l) {
    raw("[");
    for (int i = 0; i < l->count; i++) {
        const agar_degree *d = &l->note[i];
        next(); raw("{"); put("name", d->name); put("part", d->shortname); set("step", d->step); set("color", agar_interval_color(d->shortname)); raw("}");
    }
    raw("]");
}

// Which part of the grid the example needs, so that it doesn't jump while it plays.
static void crop(void) {
    agar_example x;
    int top = 5, left = 15, bottom = 0, right = 0;
    if (!agar_page_example(&song, song.learn.item, song.learn.example, &x)) return;
    if (x.kind == SHOWN_RHYTHM) {
        for (int i = 0; i < x.lanes; i++) right = MAX(right, x.lane[i].length - 1);
        top = x.lanes == 1 ? 2 : x.lanes == 2 ? 1 : 0;
        bottom = x.lanes == 1 ? 2 : x.lanes < 4 ? 2 * x.lanes - (x.lanes == 2 ? 1 : 2) : x.lanes - 1;
        left = 0;
    } else {
        for (int i = 0; i < x.count; i++) for (int k = 0; k < x.event[i].keys; k++) {
            int r = x.event[i].key[k] / 16, q = x.event[i].key[k] % 16;
            top = MIN(top, r); bottom = MAX(bottom, r); left = MIN(left, q); right = MAX(right, q);
        }
        while (right - left < 7) { if (left > 0) left--; if (right < 15 && right - left < 7) right++; }
        while (bottom - top < 2) { if (top > 0) top--; else bottom++; }
    }
    set("top", top); set("left", left); set("rows", bottom - top + 1); set("columns", right - left + 1);
    if (x.scale >= 0) {
        agar_lesson t;
        memset(&t, 0, sizeof t);
        agar_teach_scale(x.scale, x.root, 0xFFF, 0, &t);
        for (int i = 0; i < t.count; i++) if (x.note[t.note[i].pc][0]) snprintf(t.note[i].name, sizeof t.note[i].name, "%s", x.note[t.note[i].pc]);
        key("steps"); degrees(&t);
    }
}

static void chords(void) {
    agar_chord all[16];
    memset(all, 0, sizeof all);
    agar_home_key k = agar_key_of(&song, song.learn.track);
    int count = agar_read_chords(k, agar_chords_to_follow(k, song.learn.kind), all, 16);
    set("beats", atomic_load(&c->practice.beats_left));
    key("chords"); raw("[");
    for (int i = 0; i < count; i++) {
        next(); raw("{"); put("name", all[i].name); put("numeral", all[i].numeral); key("notes"); raw("[");
        for (int n = 0; n < all[i].count; n++) {
            char name[5];
            agar_spell(all[i].note[n], name);
            next(); raw("{"); put("name", name); set("job", all[i].job[n] & 3); set("color", agar_job_color(all[i].job[n])); raw("}");
        }
        raw("]}");
    }
    raw("]");
}

const char *OUT(web_learn)(void) {  // what is open there now
    const agar_learn *l = &song.learn;
    agar_lesson lesson;
    char title[48], words[400], kind[40], weak[120];
    memset(&lesson, 0, sizeof lesson);
    agar_teach(&song, &lesson);
    at = 0;
    raw("{");
    set("mode", l->mode); set("item", l->item); set("kind", l->kind); set("example", l->example); set("now", l->now);
    key("circle"); raw("{"); put("title", lesson.title); put("about", lesson.about); key("notes"); raw("[");
    for (int i = 0; i < 12; i++) {
        int pc = i * 7 % 12;
        const agar_degree *d = agar_find_degree(&lesson, pc);
        next(); raw("{"); put("name", d ? d->name : AGAR_NOTE_NAMES[pc]); set("color", d ? agar_interval_color(d->shortname) : 0); set("in", d != NULL); set("root", d && !d->up); set("pc", pc); raw("}");
    }
    raw("]}");
    if (l->mode == LEARN_PAGE) {
        agar_page_words(&song, l->item, -1, title, words);
        put("title", title); put("text", words);
        set("paper", l->item == AGAR_PAPER);
        set("chapter", agar_page_chapter(l->item)); set("hue", agar_chapter_at(agar_page_chapter(l->item))->hue);
        set("next", (l->item + 1) % agar_pages()); put("nextTitle", agar_page_title((l->item + 1) % agar_pages()));
        key("examples"); raw("[");
        for (int i = 0; i < agar_page_examples(&song, l->item); i++) { agar_page_words(&song, l->item, i, title, words); next(); raw("{"); put("title", title); put("text", words); raw("}"); }
        raw("]");
        crop();
    } else if (l->mode > LEARN_PAGE) {
        agar_words w;
        agar_practice_words(&song, &w);
        put("title", agar_game_name(l->mode)); put("text", agar_game_about(l->mode)); set("hue", agar_game_hue(l->mode));
        put("ask", w.ask); put("tell", w.tell); put("facts", w.facts);
        key("kinds"); raw("[");
        for (int i = 0; i < (l->mode == LEARN_FIND ? 5 : l->mode == LEARN_FOLLOW ? AGAR_KINDS : 0); i++) { next(); str(agar_kind_name(&song, l->mode, i, kind)); }
        raw("]");
        if (l->mode == LEARN_FOLLOW) chords();
    }
    agar_memory memory;
    agar_memory_read(c, &memory);
    put("weak", agar_memory_weak(&memory, weak, sizeof weak) ? weak : "");
    raw("}");
    return json;
}
