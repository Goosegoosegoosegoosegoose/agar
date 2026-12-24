// What you see when you do something. Every key answers the touch: it flashes white. Then comes one of four answers, the same on
// the grid, in the window and in the browser:
//
//   changed   every key that looks different now goes back to its old look once and then stays new. A card says what it was and is
//   already   nothing but the touch. The card says that it was like that before
//   can't     the key blinks red twice. The card says what is in the way
//   waits     what waits blinks slowly, as pages.c draws it. The card stays until it happens
//
// Opening a page or choosing a track is no answer: it changes the plain title. If a change can't be seen on the open page, its
// address blinks instead: the parameter in row 6 and the track in row 7.
//
// All of it is found out here, by comparing before and after. An action only has to say what it knows better, with the words in
// say.h, agar_tell or the hints in agar_answer. Audio thread, except for agar_show and agar_headline.
#include "agar.h"
#include "say.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TOUCH_MS 110
#define FLASH_MS 160      // new, old, new: this long each
#define CARD_MS 3000
#define WHITE AGAR_COLOR(0, 7)
#define RED AGAR_COLOR(1, 7)
#define ARROW " \xE2\x86\x92 "
enum { FLASH_CHANGE = 1, FLASH_CANT, FLASH_ADDRESS };
enum { SOUND_KEY = 103, LENGTH_KEY = 119, PATTERN_KEY = 114 };

// ---------------------------------------------------------------- what others can say

void agar_tell(agar_song *s, const char *name, const char *was, const char *now) {
    agar_answer *a = &s->answer;
    snprintf(a->name, sizeof a->name, "%s", name);
    snprintf(a->was, sizeof a->was, "%s", was);
    snprintf(a->now, sizeof a->now, "%s", now);
    a->told = strcmp(a->was, a->now) ? AGAR_CHANGED : AGAR_ALREADY;
}

void agar_undone(agar_core *c, int entry) {  // what that step of Undo had done, backwards
    agar_answer *a = &c->song.answer;
    char name[48];
    a->told = AGAR_CHANGED;
    if (!c->label[entry].there) return;
    snprintf(name, sizeof name, "%s", c->label[entry].name);
    snprintf(a->name, sizeof a->name, "Undone: %.38s", name);
    snprintf(a->was, sizeof a->was, "%s", c->label[entry].now);
    snprintf(a->now, sizeof a->now, "%s", c->label[entry].was);
    snprintf(a->who, sizeof a->who, "%s", c->label[entry].who);
    a->tint = c->label[entry].hue;
}

void agar_answer_forget(agar_core *c) {
    memset(c->label, 0, sizeof c->label);
    c->in_run = false;
    c->song.answer.kind = AGAR_NO_ANSWER;
    memset(c->pulses, 0, sizeof c->pulses);
    for (int k = 0; k < AGAR_KEYS; k++) { atomic_store(&c->touched_ms[k], 0); atomic_store(&c->flash_ms[k], 0); }
}

// ---------------------------------------------------------------- flashes

static uint32_t now_ms(const agar_core *c) { return atomic_load(&c->now_ms) | 1; }

// No key flashes more than three times in a second, however fast it is hit: that is the usual limit for eyes that can't take it.
static bool may(agar_core *c, int key, uint32_t in) {  // in so many ms. A touch comes at once, and runs into the red
    uint32_t now = now_ms(c), *p = c->pulses[key];
    int used = 0;
    for (int i = 0; i < 3; i++) used += p[i] && (int32_t)(now - p[i]) < 1000;
    if (used > 2) return false;
    p[0] = p[1]; p[1] = p[2]; p[2] = now + in;
    return true;
}

static void flash(agar_core *c, int key, int how, uint8_t old) {
    uint32_t now = now_ms(c), last = atomic_load(&c->flash_ms[key]);
    if ((last && now - last < 2 * FLASH_MS) || !may(c, key, how == FLASH_CANT ? 350 : FLASH_MS)) return;
    atomic_store(&c->flash[key], (uint16_t)(how << 8 | old));
    atomic_store(&c->flash_ms[key], now);
}

void agar_answer_touch(agar_core *c, int key) {
    if (may(c, key, 0)) atomic_store(&c->touched_ms[key], now_ms(c));
}

static bool slow(agar_core *c) { return atomic_load(&c->now_ms) / AGAR_BLINK_MS % 2; }

void agar_show(agar_core *c, const agar_song *s, agar_cell out[AGAR_KEYS]) {
    agar_view(c, s, out);
    for (int k = 0; k < AGAR_KEYS; k++) out[k].calm = out[k].color;
    uint32_t now = atomic_load(&c->now_ms) | 1;
    // What Copy has picked up, and Temp for as long as it is on.
    int from = -1, also = -1;
    if (s->copy == COPY_TRACK) from = 96 + s->copy_track;
    if (s->copy == COPY_PARAM) { from = 80 + s->copy_what; also = 96 + s->copy_track; }
    if (s->copy == COPY_SHEET && s->view == AV_PATTERNS && s->copy_what / 16 == s->bank) from = s->copy_what % 16;
    if (s->copy == COPY_STEP) {
        int from_window = s->window < 0 ? 0 : s->window;
        if (s->view == AV_STEPS && s->copy_track == s->cur) from = s->copy_what;
        if (s->view == AV_TRACKS && s->copy_what / 16 == from_window) from = s->copy_track * 16 + s->copy_what % 16;
        if (from < 0) from = 96 + s->copy_track;
    }
    if (from >= 80 && from < 96 && agar_view_rows(s) > 5) from = -1;
    for (int i = 0; i < 2; i++) {
        int k = i ? also : from;
        if (k >= 0 && (k < 96 || s->view != AV_TRACKS)) out[k].color = slow(c) ? WHITE : AGAR_COLOR(HUE_PICKED, 4);
    }
    if (s->temp && !slow(c) && out[115].color && now - atomic_load(&c->touched_ms[115]) > 1000) out[115].color = (uint8_t)(out[115].color / 8 * 8 + 2);
    for (int k = 0; k < AGAR_KEYS; k++) {
        uint32_t at = atomic_load(&c->flash_ms[k]), since = now - at, touched = atomic_load(&c->touched_ms[k]);
        uint16_t what = atomic_load(&c->flash[k]);
        int how = at ? what >> 8 : 0;
        if (how == FLASH_CANT && since < 480) { out[k].color = since < 90 ? WHITE : since < 220 || since >= 350 ? RED : 0; continue; }
        if (touched && now - touched < TOUCH_MS) { out[k].color = WHITE; continue; }
        if (how == FLASH_CHANGE && since >= FLASH_MS && since < 2 * FLASH_MS) out[k].color = (uint8_t)what;
        if (how == FLASH_ADDRESS && since >= FLASH_MS && since < 2 * FLASH_MS) out[k].color = WHITE;
    }
}

// ---------------------------------------------------------------- words

static const char *words(const agar_song *s, int param, int value, char *out, size_t size) {
    static const char *const FILL[3] = {"Always", "In Fill", "No Fill"};
    if (param == AP_FILL && value >= 0 && value < 3) snprintf(out, size, "%s", FILL[value]);
    else if (param == AP_SOUND && value >= 0 && value < AGAR_SOUNDS) snprintf(out, size, "%s", agar_sound_name(s->plays, value));
    else if (param >= AP_HARMONICS && param <= AP_LEVEL) snprintf(out, size, "%d%%", value);
    else agar_format(param, value, out, size);
    return out;
}
static const char *called(int param) { return param == AP_FILL ? "Fill" : param == AP_TAIL ? "Repeat end" : AGAR_PARAMS[param].name; }
static bool chosen(const agar_song *s, int track) { return track == s->cur || s->more_tracks >> track & 1; }

// The hint names a parameter: what it was and is. Of several tracks the first one that has changed counts.
static void read_param(agar_core *c) {
    agar_song *s = &c->song;
    agar_answer *a = &s->answer;
    int param = a->param, track = a->track >= 0 ? a->track : s->cur, step = a->step >= 0 ? a->step : a->track < 0 && AGAR_PARAMS[param].lock >= 0 ? c->was.step : -1;
    char was[32], now[32];
    for (int i = -1; i < AGAR_TRACKS; i++) {
        int t = i < 0 ? track : i;
        if (i >= 0 && (a->track >= 0 || !chosen(s, i))) continue;
        words(s, param, agar_get(&c->was.p.t[t], param, step), was, sizeof was);
        words(s, param, agar_get(&c->is.p.t[t], param, step), now, sizeof now);
        if (strcmp(was, now)) break;
        if (i == AGAR_TRACKS - 1) { words(s, param, agar_get(&c->is.p.t[track], param, step), now, sizeof now); snprintf(was, sizeof was, "%s", now); }
    }
    if (a->step >= 0) snprintf(a->name, sizeof a->name, "Step %d %s", a->step + 1, called(param)); else snprintf(a->name, sizeof a->name, "%s", called(param));
    snprintf(a->was, sizeof a->was, "%.23s", was);
    snprintf(a->now, sizeof a->now, "%.23s", now);
}

// Everything on a parameter's page went back to normal. If that was a single thing, it can be named.
static void read_reset(agar_core *c) {
    agar_song *s = &c->song;
    agar_answer *a = &s->answer;
    int par = a->reset - 1, only = -1, count = 0;
    const agar_track *was = &c->was.p.t[s->cur], *is = &c->is.p.t[s->cur];
    for (int p = 0; p < AP_COUNT; p++) if (p != AP_TIE && was->v[p] != is->v[p] && agar_param_key(p) == 80 + par) { only = p; count++; }
    bool more = s->more_tracks || memcmp(was->locked, is->locked, sizeof was->locked) || memcmp(was->hand, is->hand, sizeof was->hand) || memcmp(was->cycle_has, is->cycle_has, sizeof was->cycle_has) ||
                was->more_channels != is->more_channels || was->input != is->input || was->mpe != is->mpe || memcmp(was->notes, is->notes, sizeof was->notes);
    if (count == 1 && !more) { a->param = (int8_t)only; read_param(c); return; }
    snprintf(a->name, sizeof a->name, "%s %s back to normal", agar_page_label_of(par), agar_many(agar_page_label_of(par)) ? "are" : "is");
}

static void where(agar_answer *a, const char *more) {  // who it was for, and what else there is to say
    if (!a->who[0] || strstr(more, "rack ") || strstr(more, "racks ")) snprintf(a->where, sizeof a->where, "%s", more[0] ? more : a->who);
    else if (!more[0] || !strcmp(more, a->who)) snprintf(a->where, sizeof a->where, "%s", a->who);
    else snprintf(a->where, sizeof a->where, "%s. %s", a->who, more);
}

// ---------------------------------------------------------------- before and after

static void picture(agar_core *c, agar_song *s, agar_cell cells[AGAR_KEYS]) {
    if (s->cycle >= 0) agar_cycle_in(s, s->cycle);
    memset(cells, 0, AGAR_KEYS * sizeof *cells);
    agar_view(c, s, cells);
}

static void clear_hints(agar_answer *a) {
    a->told = a->tint = 0;
    a->param = a->step = a->track = -1;
    a->reset = 0;
    a->name[0] = a->was[0] = a->now[0] = a->who[0] = 0;
}

void agar_answer_before(agar_core *c, int phase) {
    if (c->in_run && phase != ANSWER_START) {
        if (phase != ANSWER_END) clear_hints(&c->song.answer);  // the end has the words of the last turn
        c->acted = -1;
        return;
    }
    c->in_run = phase == ANSWER_START;
    clear_hints(&c->song.answer);
    memcpy(&c->raw, &c->song.p, sizeof c->raw);
    memcpy(&c->was, &c->song, sizeof c->was);
    c->was_changes = c->changes;
    c->acted = -1;
    picture(c, &c->was, c->was_cells);
}

static bool elsewhere(const agar_song *a, const agar_song *b) {  // another page
    return a->view != b->view || a->help != b->help || a->learn.mode != b->learn.mode || a->learn.item != b->learn.item || a->learn.kind != b->learn.kind || ((b->view == AV_PAGE || b->view == AV_MIX) && a->par != b->par) ||
           (a->cur != b->cur && b->view != AV_TRACKS && b->view != AV_MIX) || a->cycle != b->cycle;
}
static bool shifted(const agar_song *a, const agar_song *b) {  // another part of it: nearly every key looks different then
    return a->window != b->window || a->roll_low != b->roll_low || a->octave != b->octave || a->keys_octave != b->keys_octave || (a->bank != b->bank && a->sheet == b->sheet) || a->learn.level != b->learn.level || a->learn.staff != b->learn.staff;
}
bool agar_many(const char *name) { return name[0] && name[strlen(name) - 1] == 's'; }  // "Steps are", "Time is"

static void light_up(agar_core *c, bool here) {
    const agar_song *s = &c->song;
    int rows = agar_view_rows(s);
    bool seen = false;
    uint16_t pars = 0;
    unsigned tracks = 0;
    for (int k = 0; here && k < 112; k++) {
        if (c->was_cells[k].color == c->is_cells[k].color) continue;
        if (k >= 80 && k < 96 && rows < 6) continue;  // a parameter's key says which page is open
        flash(c, k, FLASH_CHANGE, c->was_cells[k].color);
        seen |= k < 80 || k >= 104 || rows > 6;
    }
    for (int i = 0; i < AGAR_TRACKS; i++) if (memcmp(&c->raw.t[i], &s->p.t[i], sizeof s->p.t[i])) { tracks |= 1u << i; pars |= agar_keys_of(&c->raw.t[i], &s->p.t[i]); }
    if (rows < 7) for (int i = 0; i < AGAR_TRACKS; i++) if (tracks >> i & 1 && (!seen || (i != s->cur && s->view != AV_MIX))) flash(c, 96 + i, FLASH_ADDRESS, 0);
    if (seen) return;
    if (rows < 6 && __builtin_popcount(pars) < 4) for (int i = 0; i < 16; i++) if (pars >> i & 1) flash(c, 80 + i, FLASH_ADDRESS, 0);
    if (rows > 6) for (int i = 0; i < AGAR_TRACKS; i++) if (tracks >> i & 1) flash(c, i * 16, FLASH_ADDRESS, 0);
    for (int i = 0; i < AGAR_TRACKS; i++) {
        const agar_track *a = &c->raw.t[i], *b = &s->p.t[i];
        if (a->v[AP_LENGTH] != b->v[AP_LENGTH]) flash(c, LENGTH_KEY, FLASH_ADDRESS, 0);
        if (rows < 7 && s->view != AV_ROLL && s->view != AV_NOTE && memcmp(&a->v[AP_SOUND], &b->v[AP_SOUND], (AP_LEVEL - AP_SOUND + 1) * sizeof a->v[0])) flash(c, SOUND_KEY, FLASH_ADDRESS, 0);
    }
}

static void remember(agar_core *c, bool raw) {  // for Undo: what its newest step takes back
    agar_answer *a = &c->song.answer;
    int entry = (c->history_at + AGAR_UNDO - 1) % AGAR_UNDO;
    if (!raw || !c->song.undos) return;
    if (c->changes == c->was_changes && c->label[entry].there) {  // more of the same visit or slide
        if (!strcmp(c->label[entry].name, a->name)) {
            snprintf(a->was, sizeof a->was, "%s", c->label[entry].was);
            snprintf(c->label[entry].now, sizeof c->label[entry].now, "%s", a->now);
        } else {
            snprintf(c->label[entry].name, sizeof c->label[entry].name, "several changes");
            c->label[entry].was[0] = c->label[entry].now[0] = 0;
        }
        return;
    }
    snprintf(c->label[entry].name, sizeof c->label[entry].name, "%s", a->name[0] ? a->name : c->song.title);
    snprintf(c->label[entry].was, sizeof c->label[entry].was, "%s", a->was);
    snprintf(c->label[entry].now, sizeof c->label[entry].now, "%s", a->now);
    snprintf(c->label[entry].who, sizeof c->label[entry].who, "%s", a->who);
    c->label[entry].hue = a->tint;
    c->label[entry].there = true;
}

static void plain(agar_core *c, bool same_words) {  // no answer: the last words are the title
    agar_song *s = &c->song;
    agar_answer *a = &s->answer;
    if (same_words) return;
    a->kind = AGAR_NO_ANSWER;
    snprintf(a->calm, sizeof a->calm, "%s", s->title);
    snprintf(a->below, sizeof a->below, "%s", s->detail);
}

static void said(agar_core *c) { snprintf(c->said[0], sizeof c->said[0], "%s", c->song.title); snprintf(c->said[1], sizeof c->said[1], "%s", c->song.detail); }

static void calm(agar_core *c) {  // under the card is what is open now
    agar_song *s = &c->song;
    char title[sizeof s->title], detail[sizeof s->detail];
    snprintf(title, sizeof title, "%s", s->title);
    snprintf(detail, sizeof detail, "%s", s->detail);
    agar_calm(c);
    snprintf(s->answer.calm, sizeof s->answer.calm, "%s", s->title);
    snprintf(s->answer.below, sizeof s->answer.below, "%s", s->detail);
    snprintf(s->title, sizeof s->title, "%s", title);
    snprintf(s->detail, sizeof s->detail, "%s", detail);
}

static void new_page(agar_core *c) {  // its keys are others, so they don't go on flashing
    const agar_song *s = &c->song;
    const agar_learn *l = &s->learn;
    uint32_t page = (uint32_t)(s->view | (s->view == AV_PAGE || s->view == AV_MIX ? s->par + 1 : 0) << 5 | l->mode << 10 | l->kind << 15 | l->item << 20 | l->race << 28);  // Petri has many pages of its own
    if (c->on_view == page) return;
    c->on_view = page;
    for (int k = 0; k < AGAR_KEYS; k++) if (atomic_load(&c->flash[k]) >> 8 == FLASH_CHANGE) atomic_store(&c->flash_ms[k], 0);
}

void agar_answer_after(agar_core *c, int phase) {
    agar_song *s = &c->song;
    agar_answer *a = &s->answer;
    bool raw = memcmp(&c->raw, &s->p, sizeof c->raw) != 0, mine = c->in_run;
    bool same_words = !strcmp(s->title, c->said[0]) && !strcmp(s->detail, c->said[1]), away = elsewhere(&c->was, s);
    int kind = a->told, key = c->acted;
    if (phase == ANSWER_END) c->in_run = false;
    if (!raw && !kind && same_words && a->param < 0 && key < 0) return;
    if (phase == ANSWER_END && !raw && !kind) { said(c); return; }  // the knob is where it was
    memcpy(&c->is, s, sizeof c->is);
    picture(c, &c->is, c->is_cells);

    new_page(c);

    // Which answer is it?
    if (!kind && a->reset) kind = raw ? AGAR_CHANGED : AGAR_ALREADY;
    if (!kind && a->param >= 0) kind = raw ? AGAR_CHANGED : AGAR_ALREADY;
    if (!kind && raw && !away) kind = AGAR_CHANGED;
    if (!kind && !raw && !away && key >= 0 && key < 112 && c->was.latch == LATCH_CLEAR && s->latch == LATCH_NONE) kind = AGAR_ALREADY;
    if (!kind && !raw && !away && key >= 0 && key < 112 && c->was.latch == LATCH_COPY && c->was.copy && s->copy == c->was.copy && c->was.copy_what == s->copy_what && c->was.copy_track == s->copy_track) kind = AGAR_ALREADY;
    if (!kind && !raw && !away && same_words && key >= 0 && c->was.latch == s->latch && c->was.step == s->step && c->live_note[key] < 0) {
        static const char *const NAMES[5] = {"", "Mute", "Clear", "Ctrl", "Copy"};
        if (!c->was_cells[key].color) { kind = AGAR_CANT; SAY(s, "It does nothing on this page", "This key is dark"); }
        else if (s->latch) { kind = AGAR_CANT; SAY(s, "Tap another key, or that one again to end it", "%s has no use for this key", NAMES[s->latch]); }
    }
    if (!kind) { plain(c, same_words); said(c); return; }

    // Its words.
    char who[sizeof a->who];
    if (a->param >= 0 && !a->name[0]) read_param(c);
    else if (a->reset && !a->name[0] && kind == AGAR_CHANGED) read_reset(c);
    if (kind == AGAR_CHANGED && a->param >= 0 && !strcmp(a->was, a->now)) a->was[0] = a->now[0] = 0, snprintf(a->name, sizeof a->name, "%s", s->title);
    if (!a->tint) a->tint = (uint8_t)(a->param >= 0 && agar_param_key(a->param) >= 80 && agar_param_key(a->param) < 96 ? agar_key_hue(agar_param_key(a->param) - 80) : a->reset ? agar_key_hue(a->reset - 1) : key >= 0 && c->was_cells[key].color / 8 ? c->was_cells[key].color / 8 : 9);
    if (kind == AGAR_CHANGED && c->was_changes <= c->changes && strncmp(a->name, "Undone", 6)) remember(c, raw);
    snprintf(who, sizeof who, "%s", a->who);
    if (kind == AGAR_ALREADY && a->reset) {
        snprintf(a->what, sizeof a->what, "%s %s already normal", agar_page_label_of(a->reset - 1), agar_many(agar_page_label_of(a->reset - 1)) ? "are" : "is");
        where(a, "");
    } else if (kind == AGAR_ALREADY && a->name[0] && a->now[0]) {
        if (c->was.latch == LATCH_CLEAR && a->step >= 0) snprintf(a->what, sizeof a->what, "%s is the track's already", a->name);
        else snprintf(a->what, sizeof a->what, "%s %s already %s", a->name, agar_many(a->name) ? "are" : "is", a->now);
        where(a, s->view == AV_NOTE ? s->detail : "");
    } else if (kind == AGAR_ALREADY && !a->told && c->was.latch == LATCH_CLEAR) {
        snprintf(a->what, sizeof a->what, "Nothing to clear here");
        snprintf(a->where, sizeof a->where, "It is normal already");
    } else if (a->name[0]) {
        if (a->was[0] && a->now[0] && strcmp(a->was, a->now)) snprintf(a->what, sizeof a->what, "%s%s%s" ARROW "%s", a->name, a->name[0] ? " " : "", a->was, a->now);
        else snprintf(a->what, sizeof a->what, "%s%s%s", a->name, a->now[0] ? " " : "", a->now);
        where(a, s->detail);
    } else {
        snprintf(a->what, sizeof a->what, "%s", s->title);
        snprintf(a->where, sizeof a->where, "%s", s->detail);
    }
    a->kind = (uint8_t)kind;
    a->hue = a->tint;
    a->at = now_ms(c);
    a->number++;
    calm(c);
    said(c);

    // Its lights. Not while a knob turns: it flashes when it is let go.
    if (kind == AGAR_CANT && key >= 0) flash(c, key, FLASH_CANT, 0);
    if (kind == AGAR_CHANGED && phase != ANSWER_ON && phase != ANSWER_SLIDE && !(mine && phase == ANSWER_WHOLE)) light_up(c, !away && !shifted(&c->was, s));
}

void agar_answer_sync(agar_core *c) {
    agar_song *s = &c->song;
    bool same = (int)(c->on_view & 31) == s->view;
    int kind = s->answer.kind;
    new_page(c);
    if (!strcmp(s->title, c->said[0]) && !strcmp(s->detail, c->said[1])) return;
    plain(c, false);
    if (same) s->answer.kind = (uint8_t)kind;  // these words came by themselves: a card stays for its time, and they come after it
    said(c);
}

// ---------------------------------------------------------------- what the window shows

static bool waiting(const agar_song *s) {
    switch (s->answer.until) {
        case UNTIL_MUTES: return s->staged;
        case UNTIL_SHEET: return s->next_sheet >= 0;
        case UNTIL_COPIED: return s->copy;
        default: return s->view == AV_NOTE && s->note.armed;
    }
}

void agar_headline(agar_core *c, const agar_song *s, agar_head *out) {
    const agar_answer *a = &s->answer;
    bool shows = a->kind && (a->kind == AGAR_WAITS ? waiting(s) : (atomic_load(&c->now_ms) | 1) - a->at < CARD_MS);
    out->kind = shows ? a->kind : AGAR_NO_ANSWER;
    out->hue = a->hue;
    snprintf(out->what, sizeof out->what, "%s", shows ? a->what : a->calm);
    snprintf(out->where, sizeof out->where, "%s", shows ? a->where : a->below);
}
