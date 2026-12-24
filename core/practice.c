// What is open on the Keys page besides the plain keys: a theory page or a game. Runs on the audio thread, driven by
// the same queues as everything else. It never touches a track: it only reads the scale, and plays on the track's channels.
//
// Right and wrong can be seen without reading, and without giving a note another color:
//   a white wave runs out from the key    right
//   the key flickers                      wrong
//   another key blinks white              that one was meant
#include "practice.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WAVE_MS 450
#define SHAKE_MS 420
#define FLASH_MS 330            // how long a note of an example shows white
#define PAUSE 1.1               // seconds between an answer and the next question
#define WHITE 7
#define HUE_KEYS 9              // Next and Show me
enum { K_NEXT = 2, K_SHOW = 8 };  // in the bottom row

_Static_assert(AGAR_SCALES <= MEM_SCALES - 2, "the last two were for five notes once");

static int clamp(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }
static int mod(int a, int n) { return ((a % n) + n) % n; }
#define COUNT(a) (int)(sizeof(a) / sizeof *(a))

static uint32_t dice(agar_practice *p, uint32_t sides) {  // our own, so the tracks' chances stay as they are
    uint32_t x = p->rng ? p->rng : 0x2545F491u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    p->rng = x;
    return x % sides;
}

// ---------------------------------------------------------------- memory

static void keep(agar_core *c) {
    agar_practice *p = &c->practice;
    atomic_fetch_add(&p->kept_seq, 1);
    memcpy(&p->kept, &p->memory, sizeof p->kept);
    atomic_fetch_add(&p->kept_seq, 1);
    atomic_fetch_add(&p->changes, 1);
}
static uint8_t more(uint8_t n) { return n < 255 ? (uint8_t)(n + 1) : n; }
static void note_right(agar_core *c, int item) {
    agar_memory *m = &c->practice.memory;
    m->item[item].need = (uint8_t)(m->item[item].need * 5 / 8);
    m->item[item].right = more(m->item[item].right);
    m->item[item].run = more(m->item[item].run);
    keep(c);
}
static void note_miss(agar_core *c, int item) {
    agar_memory *m = &c->practice.memory;
    m->item[item].need = (uint8_t)clamp(m->item[item].need + 80, 0, 255);
    m->item[item].wrong = more(m->item[item].wrong);
    m->item[item].run = 0;
    keep(c);
}
// What was missed comes up most, what is new next, what is known least. But it does come up.
static uint32_t weight(const agar_memory *m, int item) {
    return 4 + m->item[item].need / 3u + (!m->item[item].right && !m->item[item].wrong ? 6 : 0);
}
static int choose(agar_core *c, int first, int count, unsigned allowed) {
    uint32_t all = 0;
    for (int i = 0; i < count; i++) if (allowed >> i & 1) all += weight(&c->practice.memory, first + i);
    if (!all) return 0;
    uint32_t at = dice(&c->practice, all);
    for (int i = 0; i < count; i++) {
        if (!(allowed >> i & 1)) continue;
        uint32_t w = weight(&c->practice.memory, first + i);
        if (at < w) return i;
        at -= w;
    }
    return 0;
}

void agar_memory_read(agar_core *c, agar_memory *out) {
    for (;;) {
        uint32_t a = atomic_load(&c->practice.kept_seq);
        if (a & 1) continue;
        memcpy(out, &c->practice.kept, sizeof *out);
        atomic_thread_fence(memory_order_acquire);
        if (atomic_load(&c->practice.kept_seq) == a) return;
    }
}
uint32_t agar_memory_changes(agar_core *c) { return atomic_load(&c->practice.changes); }

int agar_memory_save(agar_core *c, char *out, int size) {
    agar_memory m;
    int at = 0;
    agar_memory_read(c, &m);
#define PUT(...) do { int n = snprintf(out + at, (size_t)(size - at), __VA_ARGS__); if (n < 0 || n >= size - at) return -1; at += n; } while (0)
    if (size < 1) return -1;
    PUT("learn 1\npage %d find %d echo %d follow %d\n", m.last_page, m.find_best, m.echo_best, m.follow_best);
    PUT("read %u %u %u %u\n", m.read[0] & 0xFFFF, m.read[0] >> 16, m.read[1] & 0xFFFF, m.read[1] >> 16);
    for (int t = 0; t <= LEARN_SEEK - LEARN_HEAR; t++) for (int i = 0; i < AGAR_SUBJECTS; i++) if (m.rank[t][i].level) PUT("rank %d %d %d %d %d %d\n", t, i, m.rank[t][i].level, m.rank[t][i].reached, m.rank[t][i].best, m.rank[t][i].slipped);
    if (m.staff) PUT("staff 1\n");
    for (int i = 0; i < AGAR_COURSES; i++) if (m.days[i]) PUT("course %d %d\n", i, m.days[i]);
    if (m.at.day) PUT("at %d %d\n", m.at.day, m.at.over);
    if (m.today.count) PUT("today %d %d %d\n", m.today.date, m.today.count, m.today.over);
    for (int i = 0; i < m.today.count && i < AGAR_TASKS; i++) PUT("part %d %d %d %d %d %d\n", i, m.today.task[i].mode, m.today.task[i].item, m.today.task[i].level, m.today.task[i].goal, m.today.task[i].staff);
    for (int i = 0; i < AGAR_FIND_KINDS; i++) if (m.race[i]) PUT("race %d %d\n", i, m.race[i]);
    if (m.last_date) PUT("row %d %d\n", m.last_date, m.in_a_row);
    for (int t = 0; t < LEARN_MODES; t++) for (int i = 0; i < AGAR_SUBJECTS; i++) if (m.seen[t][i]) PUT("seen %d %d %d\n", t, i, m.seen[t][i]);
    for (int i = 0; i < MEM_ITEMS; i++)
        if (m.item[i].right || m.item[i].wrong) PUT("item %d %d %d %d %d\n", i, m.item[i].need, m.item[i].right, m.item[i].wrong, m.item[i].run);
    for (int i = 0; i < MEM_SCALES; i++) for (int k = 0; k < 12; k++)
        if (m.fastest[i][k] || m.in_dark[i][k]) PUT("fade %d %d %d %d\n", i, k, m.fastest[i][k], m.in_dark[i][k]);
    PUT("end\n");
#undef PUT
    return at;
}

static bool word(const char **p, const char *end, char out[16]) {
    int n = 0;
    while (*p < end && (unsigned char)**p <= ' ') (*p)++;
    for (; *p < end && (unsigned char)**p > ' '; (*p)++) if (n < 15) out[n++] = **p;
    out[n] = 0;
    return n > 0;
}
static int number(const char **p, const char *end, int most) {
    char w[16];
    return word(p, end, w) ? clamp((int)strtol(w, NULL, 10), 0, most) : 0;
}
bool agar_memory_load(agar_core *c, const char *text, int length) {
    agar_memory m;
    const char *p = text, *end = text + length;
    char w[16];
    if (!word(&p, end, w) || strcmp(w, "learn") || number(&p, end, 1000) < 1) return false;
    memset(&m, 0, sizeof m);
    while (word(&p, end, w) && strcmp(w, "end")) {
        if (!strcmp(w, "page")) m.last_page = (uint8_t)number(&p, end, agar_pages());
        else if (!strcmp(w, "find")) m.find_best = (uint16_t)number(&p, end, 60000);
        else if (!strcmp(w, "echo")) m.echo_best = (uint16_t)number(&p, end, 12);
        else if (!strcmp(w, "follow")) m.follow_best = (uint16_t)number(&p, end, 100);
        else if (!strcmp(w, "item")) {
            int i = number(&p, end, MEM_ITEMS), v[4];
            for (int k = 0; k < 4; k++) v[k] = number(&p, end, 255);
            if (i == MEM_ITEMS) continue;
            m.item[i].need = (uint8_t)v[0]; m.item[i].right = (uint8_t)v[1]; m.item[i].wrong = (uint8_t)v[2]; m.item[i].run = (uint8_t)v[3];
        } else if (!strcmp(w, "read")) {
            for (int k = 0; k < 4; k++) m.read[k / 2] |= (uint32_t)number(&p, end, 0xFFFF) << k % 2 * 16;
        } else if (!strcmp(w, "staff")) m.staff = number(&p, end, 1);
        else if (!strcmp(w, "rank")) {
            int t = number(&p, end, LEARN_SEEK - LEARN_HEAR + 1), i = number(&p, end, AGAR_SUBJECTS), v[4];
            for (int k = 0; k < 4; k++) v[k] = number(&p, end, k < 2 ? AGAR_LEVELS + 1 : k < 3 ? 60000 : 1);
            if (t > LEARN_SEEK - LEARN_HEAR || i == AGAR_SUBJECTS) continue;
            m.rank[t][i] = (agar_rank){(uint8_t)v[0], (uint8_t)v[1], (uint8_t)v[3], (uint16_t)v[2]};
        } else if (!strcmp(w, "course")) {
            int i = number(&p, end, AGAR_COURSES), bits = number(&p, end, 0xFFFF);
            if (i < AGAR_COURSES) m.days[i] = (uint16_t)bits;
        } else if (!strcmp(w, "at")) {
            m.at.day = (uint8_t)number(&p, end, AGAR_TODAY + 1);
            m.at.over = (uint8_t)number(&p, end, 255);
        } else if (!strcmp(w, "today")) {
            m.today.date = (uint16_t)number(&p, end, 0xFFFF);
            m.today.count = (uint8_t)number(&p, end, AGAR_TASKS);
            m.today.over = (uint8_t)number(&p, end, 255);
        } else if (!strcmp(w, "part")) {
            int i = number(&p, end, AGAR_TASKS), v[5];
            for (int k = 0; k < 5; k++) v[k] = number(&p, end, 255);
            if (i < AGAR_TASKS) m.today.task[i] = (agar_task){(uint8_t)v[0], (uint8_t)v[1], (uint8_t)v[2], (uint8_t)v[3], v[4] > 0};
        } else if (!strcmp(w, "race")) {
            int i = number(&p, end, AGAR_FIND_KINDS), most = number(&p, end, 999);
            if (i < AGAR_FIND_KINDS) m.race[i] = (uint16_t)most;
        } else if (!strcmp(w, "row")) {
            m.last_date = (uint16_t)number(&p, end, 0xFFFF);
            m.in_a_row = (uint16_t)number(&p, end, 0xFFFF);
        } else if (!strcmp(w, "seen")) {
            int t = number(&p, end, LEARN_MODES), i = number(&p, end, AGAR_SUBJECTS), date = number(&p, end, 0xFFFF);
            if (t < LEARN_MODES && i < AGAR_SUBJECTS) m.seen[t][i] = (uint16_t)date;
        } else if (!strcmp(w, "fade")) {
            int i = number(&p, end, MEM_SCALES), k = number(&p, end, 12), tenths = number(&p, end, 60000), dark = number(&p, end, 255);
            if (i == MEM_SCALES || k == 12) continue;
            m.fastest[i][k] = (uint16_t)tenths;
            m.in_dark[i][k] = (uint8_t)dark;
        }
    }
    for (int i = 0; i < m.today.count; i++) {  // a plan that can't be followed is made again
        const agar_task *t = &m.today.task[i];
        bool good = t->goal && t->goal < 100 && (agar_exercise(t->mode) ? t->item < AGAR_SUBJECTS && t->level && t->level <= agar_levels(t->mode, t->item) : t->mode == LEARN_FIND ? t->item < AGAR_FIND_KINDS : (t->mode == LEARN_FADE || t->mode == LEARN_ECHO) && t->item < AGAR_WAYS);
        if (!good) memset(&m.today, 0, sizeof m.today);
    }
    m.today.over &= (uint8_t)((1 << m.today.count) - 1);
    int was = 1;  // take it back if it hasn't been picked up, wait if it is being copied right now
    while (!atomic_compare_exchange_weak(&c->practice.bringing, &was, 3) && was != 0) was = 1;
    memcpy(&c->practice.brought, &m, sizeof m);
    atomic_store(&c->practice.bringing, 1);
    return true;
}

// ---------------------------------------------------------------- playing

static agar_learn *open_now(agar_core *c) { return &c->song.learn; }
static const agar_track *our_track(const agar_song *s) { return &s->p.t[s->learn.track]; }
static double a_second(agar_core *c) { return atomic_load(&c->tempo_x100) / 100. * 4 / 60; }  // in 16ths

static void cue(agar_core *c, double at, int note, int velocity, double length, int event) {
    agar_practice *p = &c->practice;
    if (p->cue_at == p->cues) p->cue_at = p->cues = 0;
    if (p->cues == AGAR_CUES) return;
    int i = p->cues++;
    for (; i > p->cue_at && p->cue[i - 1].at > at; i--) p->cue[i] = p->cue[i - 1];
    p->cue[i] = (agar_cue){.at = at, .length = (float)length, .note = (int16_t)note, .velocity = (uint8_t)clamp(velocity, 1, 127), .track = (uint8_t)(agar_exercise(c->song.learn.mode) ? p->ear_track : c->song.learn.track), .event = (int8_t)event};
}

double agar_practice_next(agar_core *c) { return c->practice.cue_at < c->practice.cues ? c->practice.cue[c->practice.cue_at].at : INFINITY; }

static void next_chord(agar_core *c, double at);

bool agar_practice_cue(agar_core *c, double at, agar_cue *out) {
    agar_practice *p = &c->practice;
    agar_learn *l = open_now(c);
    while (p->cue_at < p->cues && p->cue[p->cue_at].at <= at + 1e-9) {
        agar_cue q = p->cue[p->cue_at++];
        if (q.note == NEXT_CHORD) { next_chord(c, q.at); continue; }
        if (l->mode == LEARN_FOLLOW) {  // the line Agar plays over the chords
            if (q.event >= 0) { l->line = (uint8_t)q.event; l->line_ms = atomic_load(&c->now_ms) | 1; c->dirty = true; }
        } else if (q.event != l->now || q.note == ONLY_LIGHTS) {
            l->now = q.event;
            l->now_ms = atomic_load(&c->now_ms) | 1;
            if (q.event < 0 && l->turn == TURN_LISTEN) { l->turn = l->mode == LEARN_ECHO || agar_exercise(l->mode) ? TURN_YOURS : TURN_WAIT; p->at = 0; agar_practice_say(c); }
            if (q.event < 0) p->lanes = 0;
            c->dirty = true;
        }
        if (q.note < 0) continue;
        *out = q;
        return true;
    }
    return false;
}

void agar_practice_say(agar_core *c) {
    agar_words w;
    agar_practice_words(&c->song, &w);
    snprintf(c->song.title, sizeof c->song.title, "%s", w.ask);
    snprintf(c->song.detail, sizeof c->song.detail, "%s", w.tell);
    c->dirty = true;
}

void agar_practice_stop(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_learn *l = open_now(c);
    if (l->turn == TURN_LISTEN) { l->turn = l->mode == LEARN_ECHO || agar_exercise(l->mode) ? TURN_YOURS : TURN_WAIT; p->at = 0; }
    p->cues = p->cue_at = p->lanes = 0;
    p->runs = false;
    p->hush = true;
    p->then = THEN_NOTHING;
    p->line = 0;
    l->now = -1;
    l->line = NO_KEY;
    atomic_store(&p->beats_left, 0);
    for (int i = 0; i < AGAR_LANES; i++) atomic_store(&p->column[i], NO_KEY);
    c->dirty = true;
}

static void wave(agar_core *c, int key) { open_now(c)->wave = (uint8_t)key; open_now(c)->wave_ms = atomic_load(&c->now_ms) | 1; }
static void shake(agar_core *c, int key) { open_now(c)->shake = (uint8_t)key; open_now(c)->shake_ms = atomic_load(&c->now_ms) | 1; }
static void later(agar_core *c, double seconds, int then) { c->practice.after = c->now + seconds; c->practice.then = then; }

static int velocity(const agar_core *c) { return agar_get(our_track(&c->song), AP_VELOCITY, -1); }

uint32_t agar_dice(agar_core *c, uint32_t sides) { return dice(&c->practice, sides); }
int agar_choose(agar_core *c, int first, int count, unsigned allowed) { return choose(c, first, count, allowed); }
void agar_right(agar_core *c, int item) { note_right(c, item); }
void agar_missed(agar_core *c, int item) { note_miss(c, item); }
void agar_keep_memory(agar_core *c) { keep(c); }
void agar_later(agar_core *c, double seconds, int then) { later(c, seconds, then); }
double agar_second(agar_core *c) { return a_second(c); }
int agar_loudness(const agar_core *c) { return velocity(c); }
void agar_cue_note(agar_core *c, double at, int note, int velocity_, double length, int event) { cue(c, at, note, velocity_, length, event); }
void agar_wave(agar_core *c, int key) { wave(c, key); }
void agar_shake(agar_core *c, int key) { shake(c, key); }

double agar_next_bar(agar_core *c) {  // while something runs, start with it
    double start = c->clock + .06 * a_second(c), place = atomic_load(&c->place) + start - c->clock;
    return atomic_load(&c->running) ? start + ceil(place / 16 - 1e-6) * 16 - place : start;
}

static void play_rhythm(agar_core *c, const agar_example *x) {
    agar_practice *p = &c->practice;
    double start = agar_next_bar(c);
    int root = 48 + our_track(&c->song)->v[AP_ROOT];
    p->lanes = x->lanes;
    p->rhythm_from = start;
    for (int i = 0; i < x->lanes; i++) {
        agar_lane l = p->lane[i] = x->lane[i];
        int note = i || x->lanes == 1 || x->lane[1].from > 0 ? root : root + 12;  // two at once: one high, one low
        for (int k = 0; l.from + k * l.step < l.to - 1e-3; k++) {
            if (!(l.hits >> k % l.length & 1)) continue;
            int gap = 1;
            while (!(l.hits >> (k + gap) % l.length & 1)) gap++;
            double at = l.from + (k + (x->swing && k % 2 ? 1 / 3. : 0)) * l.step;
            cue(c, start + at, note, velocity(c) + (l.loud >> k % l.length & 1 ? 22 : -8), gap * l.step * .92 - (x->swing ? .3 : 0), 0);
        }
    }
    cue(c, start + x->length, ONLY_LIGHTS, 1, 0, -1);
}

static void play_example(agar_core *c, const agar_example *x) {
    if (x->kind == SHOWN_RHYTHM) { play_rhythm(c, x); return; }
    double start = c->clock + .06 * a_second(c), second = a_second(c);
    for (int i = 0; i < x->count; i++) {
        const agar_event *e = &x->event[i];
        for (int k = 0; k < e->keys; k++)
            cue(c, start + e->at * second, agar_learn_note(&c->song, e->key[k]), velocity(c) - (e->keys > 1 ? 10 : 0), (e->length * .96) * second, i);
    }
    cue(c, start + x->length * second, ONLY_LIGHTS, 1, 0, -1);
}

static void show_example(agar_core *c) {
    agar_example x;
    agar_practice_stop(c);
    if (agar_page_example(&c->song, open_now(c)->item, open_now(c)->example, &x)) play_example(c, &x);
    agar_practice_say(c);
}

// The whole scale, up and down, where the hand plays it.
static int path_up(const agar_lesson *l, int i) { return i == l->count ? 12 : l->note[i].up; }
static int make_path(int way, int n, uint8_t out[128]) {  // Fade: which note of the scale comes when. n is the root on top. It begins and ends on the same one
    int k = 0;
    if (n < 4) way = 0;
    if (way == 1) { for (int i = 0; i + 2 <= n; i++) { out[k++] = (uint8_t)i; out[k++] = (uint8_t)(i + 2); } for (int i = n - 2; i > 0; i--) { out[k++] = (uint8_t)i; out[k++] = (uint8_t)(i + 1); } out[k++] = 0; }
    else if (way == 2 || way == 3) {
        int g = way + 1;
        for (int i = 0; i + g - 1 <= n; i++) for (int j = 0; j < g; j++) out[k++] = (uint8_t)(i + j);
        for (int i = n - 1; i - g + 1 >= 0; i--) for (int j = 0; j < g; j++) out[k++] = (uint8_t)(i - j);
    } else if (way == 4) { for (int i = 0; i < n; i += 2) out[k++] = (uint8_t)i; int top = k; out[k++] = (uint8_t)n; while (top--) out[k++] = out[top]; }
    else if (way == 5) for (int i = 0; i <= 2 * n; i++) out[k++] = (uint8_t)(i <= n ? n - i : i - n);
    else for (int i = 0; i <= 2 * n; i++) out[k++] = (uint8_t)(i <= n ? i : 2 * n - i);
    return k;
}
static int key_in_order(const agar_lesson *l, int i) {
    for (int k = 0; k < LEARN_KEYS; k++) if (l->order[k] == i) return k;
    return NO_KEY;
}

// ---------------------------------------------------------------- Fade

static int fade_slot(const agar_song *s) { return our_track(s)->v[AP_SCALE]; }

static void put_out(agar_core *c) {  // the lights of this stage: two notes at a time, then the root
    agar_practice *p = &c->practice;
    agar_learn *l = open_now(c);
    int root = our_track(&c->song)->v[AP_ROOT], pairs = (p->drops + 1) / 2;
    unsigned dark = 0;
    for (int i = 0; i < p->drops && i < p->stage * 2; i++) dark |= 1u << p->drop[i];
    if (p->stage > pairs) dark |= 1u << root;
    l->dark = (uint16_t)dark;
    l->lights = (uint8_t)(p->drops + 1 - __builtin_popcount(dark));
}
static int last_stage(const agar_core *c) { return (c->practice.drops + 1) / 2 + 1; }

static void begin_fade(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_learn *l = open_now(c);
    int root = our_track(&c->song)->v[AP_ROOT];
    agar_teach(&c->song, &c->lesson);
    p->drops = p->stage = 0;
    p->steps = make_path(l->kind, c->lesson.count, p->path);
    p->way_best = 0;
    unsigned used = 0;
    for (int i = 0; i < p->steps; i++) used |= 1u << p->path[i] % c->lesson.count;
    for (int i = 0; i < c->lesson.count; i++) {  // what you miss stays longest
        int pc = c->lesson.note[i].pc, k = p->drops;
        if (pc == root || !(used >> i & 1)) continue;
        for (; k > 0 && p->memory.item[MEM_NOTE + p->drop[k - 1]].need > p->memory.item[MEM_NOTE + pc].need; k--) p->drop[k] = p->drop[k - 1];
        p->drop[k] = (uint8_t)pc;
        p->drops++;
    }
    if (c->song.lights == LIGHTS_ROOTS) p->stage = (p->drops + 1) / 2;
    p->at = 0;
    l->turn = TURN_WAIT;
    l->blink = NO_KEY;
    l->before = l->kind ? 0 : p->memory.fastest[fade_slot(&c->song)][root];
    l->tenths = 0;
    l->slips = l->back_on = l->in_dark = 0;
    l->streak = 0;
    put_out(c);
}

static int fade_note(const agar_core *c, int at) {
    const agar_practice *p = &c->practice;
    return p->base + path_up(&c->lesson, p->path[clamp(at, 0, p->steps - 1)]) - (c->song.learn.kind == 5 ? 12 : 0);
}
static int nearest_key(const agar_song *s, int from, int note, bool any_octave) {
    int best = NO_KEY, least = 1000;
    for (int k = 0; k < LEARN_KEYS; k++) {
        int n = agar_learn_note(s, k), away = abs(k / 16 - from / 16) * 2 + abs(k % 16 - from % 16);
        if ((any_octave ? mod(n - note, 12) : n - note) || k == from || away >= least) continue;
        least = away;
        best = k;
    }
    return best;
}

static void fade_run(agar_core *c, int note) {
    agar_practice *p = &c->practice;
    p->base = note;
    p->at = 1;
    p->began = p->pressed = c->now;
    open_now(c)->slips = 0;
    open_now(c)->blink = NO_KEY;
    open_now(c)->turn = TURN_YOURS;
}

static void fade_done(agar_core *c, int key) {
    agar_practice *p = &c->practice;
    agar_learn *l = open_now(c);
    int root = our_track(&c->song)->v[AP_ROOT], slot = fade_slot(&c->song), base = p->base, home = agar_key_of(&c->song, l->track).minor ? MEM_MINOR : MEM_MAJOR;
    uint16_t *fastest = l->kind ? &p->way_best : &p->memory.fastest[slot][root];
    if (l->slips) {
        l->turn = TURN_WAIT;
        l->tenths = 0;
    } else {
        l->tenths = (uint16_t)clamp((int)lround((c->now - p->began) * 10), 1, 60000);
        l->before = *fastest;
        if (!*fastest || l->tenths < *fastest) *fastest = l->tenths;
        l->streak++;
        l->back_on = 0;
        if (p->stage == last_stage(c)) {
            l->in_dark++;
            if (l->in_dark > p->memory.in_dark[slot][root]) p->memory.in_dark[slot][root] = l->in_dark;
        } else {
            p->stage++;
        }
        put_out(c);
        note_right(c, home + root);
        wave(c, key);
        l->turn = TURN_RIGHT;
    }
    int turn = l->turn;
    if (agar_train_turn(c, turn == TURN_RIGHT)) return;
    fade_run(c, base);  // the last note is the first of the next run
    l->turn = (uint8_t)turn;
}

static void fade_key(agar_core *c, int key, int note) {
    agar_practice *p = &c->practice;
    agar_learn *l = open_now(c);
    int root = our_track(&c->song)->v[AP_ROOT];
    bool home = mod(note, 12) == root;
    if (l->turn == TURN_LISTEN) agar_practice_stop(c);
    if (p->at <= 1 && home) { fade_run(c, note); return; }
    if (!p->at) {
        shake(c, key);
        l->blink = (uint8_t)nearest_key(&c->song, key, root, true);
        l->turn = TURN_WRONG;
        return;
    }
    if (p->at == 1 && c->now - p->began > 1.5) p->began = c->now - .4;  // they took a breath first
    if (note == fade_note(c, p->at)) {
        p->pressed = c->now;
        l->blink = NO_KEY;
        l->turn = TURN_YOURS;
        if (++p->at >= p->steps) fade_done(c, key);
        return;
    }
    if (note == fade_note(c, p->at - 1)) return;  // the same key once more: no harm
    if (home && (l->slips || c->now - p->pressed > .8)) { fade_run(c, note); return; }  // from the start again
    int meant = fade_note(c, p->at), pc = mod(meant, 12), up = mod(meant - p->base, 12);
    shake(c, key);
    l->blink = (uint8_t)nearest_key(&c->song, key, meant, false);
    l->turn = TURN_WRONG;
    l->streak = l->in_dark = 0;
    if (l->slips++) return;
    l->back_on = p->stage > 0;
    if (p->stage) p->stage--;
    for (int i = 0; i + 1 < p->drops; i++) if (p->drop[i] == pc) { p->drop[i] = p->drop[i + 1]; p->drop[i + 1] = (uint8_t)pc; }
    put_out(c);
    note_miss(c, MEM_NOTE + pc);
    note_miss(c, MEM_INTERVAL + (up ? up : 12) - 1);
    note_miss(c, (agar_key_of(&c->song, l->track).minor ? MEM_MINOR : MEM_MAJOR) + root);
}

static void fade_show(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_practice_stop(c);
    double at = c->clock + .06 * a_second(c), step = (p->steps > 30 ? .2 : .3) * a_second(c);
    for (int i = 0; i < p->steps; i++) {
        int key = key_in_order(&c->lesson, p->path[i]);
        cue(c, at + i * step, agar_learn_note(&c->song, key), velocity(c), step * .96, key);
    }
    cue(c, at + p->steps * step, ONLY_LIGHTS, 1, 0, -1);
    p->at = 0;
    open_now(c)->blink = NO_KEY;
    open_now(c)->turn = TURN_LISTEN;
}

// ---------------------------------------------------------------- Find it

static const struct { const char *name, *full; int up, letters; } ASKED[] = {
    {"m2", "minor 2nd", 1, 1}, {"M2", "major 2nd", 2, 1}, {"m3", "minor 3rd", 3, 2}, {"M3", "major 3rd", 4, 2}, {"P4", "perfect 4th", 5, 3},
    {"tritone", "augmented 4th", 6, 3}, {"P5", "perfect 5th", 7, 4}, {"m6", "minor 6th", 8, 5}, {"M6", "major 6th", 9, 5}, {"m7", "minor 7th", 10, 6}, {"M7", "major 7th", 11, 6}};
static const char *const NAMES[7] = {"tonic", "supertonic", "mediant", "subdominant", "dominant", "submediant", "leading tone"};
static const char *const JOBS[4] = {"root", "3rd", "5th", "7th"};
static const int CHORD_UP[3][4] = {{0, 4, 7, 11}, {0, 3, 7, 10}, {0, 4, 7, 10}};  // major, minor, dominant 7th

static agar_name any_name(agar_core *c, int pc) {  // as the chosen key spells it, or either name of a black key
    agar_home_key k = agar_key_of(&c->song, open_now(c)->track);
    if (dice(&c->practice, 3)) for (int i = 0; i < 7; i++) if (agar_pitch_class(agar_degree_name(k, i)) == pc && abs(agar_degree_name(k, i).shift) < 2) return agar_degree_name(k, i);
    int shift = 0xAB5 >> pc & 1 ? 0 : dice(&c->practice, 2) ? 1 : -1;
    for (int letter = 0; letter < 7; letter++) { agar_name n = {(int8_t)letter, (int8_t)shift}; if (agar_pitch_class(n) == pc) return n; }
    return (agar_name){0, 0};
}

static int find_keys(const agar_learn *l) { return l->race ? 80 : LEARN_KEYS; }  // in a race row 6 is the time
static int middle_key(agar_core *c, int pc, int up) {  // with room on the grid for an interval above it
    int best = NO_KEY, least = 1000;
    for (int k = 0; k < find_keys(open_now(c)); k++) {
        int away = abs(2 * (k % 16) - 15) + abs(k / 16 - 3) * 4 + (int)dice(&c->practice, 9);
        if (mod(agar_learn_note(&c->song, k), 12) != pc || agar_shape_key(k, up) < 0 || away >= least) continue;
        least = away;
        best = k;
    }
    return best;
}

static bool right_key(const agar_core *c, int key) { return mod(agar_learn_note(&c->song, key), 12) == agar_pitch_class(c->song.learn.wanted); }

static void ask(agar_core *c) {
    static const uint8_t KINDS[AGAR_FIND_KINDS][8] = {  // what the questions on each subject are made of. The last: about all of them
        {ASK_NOTE, ASK_NOTE, ASK_EVERY, ASK_NOTE, ASK_NOTE, ASK_EVERY, ASK_NOTE, ASK_NOTE}, {ASK_INTERVAL, ASK_INTERVAL, ASK_INTERVAL, ASK_INTERVAL, ASK_INTERVAL, ASK_INTERVAL, ASK_INTERVAL, ASK_INTERVAL},
        {ASK_DEGREE, ASK_NAME, ASK_DEGREE, ASK_DEGREE, ASK_NAME, ASK_DEGREE, ASK_NAME, ASK_DEGREE}, {ASK_SIGNATURE, ASK_SIGNATURE, ASK_RELATIVE, ASK_SIGNATURE, ASK_RELATIVE, ASK_SIGNATURE, ASK_SIGNATURE, ASK_SIGNATURE},
        {ASK_CHORD, ASK_CHORD, ASK_CHORD, ASK_CHORD, ASK_CHORD, ASK_CHORD, ASK_CHORD, ASK_CHORD}, {ASK_NUMERAL, ASK_NUMERAL, ASK_NUMERAL, ASK_NUMERAL, ASK_NUMERAL, ASK_NUMERAL, ASK_NUMERAL, ASK_NUMERAL},
        {ASK_NOTE, ASK_INTERVAL, ASK_CHORD, ASK_SIGNATURE, ASK_NUMERAL, ASK_DEGREE, ASK_NAME, ASK_EVERY}};
    agar_practice *p = &c->practice;
    agar_learn *l = open_now(c);
    agar_home_key k = agar_key_of(&c->song, l->track);
    uint8_t was_ask = l->ask, was_what = l->what;
    agar_name was = l->wanted;
    l->turn = TURN_YOURS;
    l->blink = l->from_key = NO_KEY;
    for (int tries = 0; tries < 6; tries++) {  // not the same one twice in a row
        do l->ask = KINDS[clamp(l->kind, 0, AGAR_FIND_KINDS - 1)][dice(p, 8)]; while (l->race && l->ask == ASK_EVERY);  // that takes too long
        l->minor = k.minor;
        l->from = k.root;
        switch (l->ask) {
            case ASK_INTERVAL: {
                l->what = (uint8_t)choose(c, MEM_INTERVAL, 11, 0x7FF);
                p->thing = MEM_INTERVAL + l->what;
                int up = ASKED[l->what].up, letters = ASKED[l->what].letters;
                for (int i = 0; i < 12; i++) {  // from a note whose answer has an everyday name
                    l->from = dice(p, 5) ? agar_degree_name(k, (int)dice(p, 7)) : any_name(c, choose(c, MEM_NOTE, 12, 0xFFF));
                    l->wanted = agar_above(l->from, up, letters);
                    if (abs(l->from.shift) < 2 && abs(l->wanted.shift) < 2) break;
                }
                break;
            }
            case ASK_CHORD: {
                int seven = !dice(p, 4), job = seven ? 3 : 1 + (int)(dice(p, 3) > 1);
                bool own = dice(p, 5) > 1;
                int at = (int)dice(p, 7), third = mod(agar_pitch_class(agar_degree_name(k, (at + 2) % 7)) - agar_pitch_class(agar_degree_name(k, at)), 12);
                l->minor = (uint8_t)(own ? third == 3 : dice(p, 2));
                l->from = own ? agar_degree_name(k, at) : agar_best_name((int)dice(p, 12), l->minor);
                if (seven && !l->minor) l->minor = 2;
                l->what = (uint8_t)job;
                l->wanted = agar_above(l->from, CHORD_UP[l->minor][job], job * 2);
                p->thing = MEM_INTERVAL + CHORD_UP[l->minor][job] - 1;
                break;
            }
            case ASK_NUMERAL:
                l->what = (uint8_t)choose(c, MEM_NUMERAL, 7, 0x7E);
                l->wanted = agar_degree_name(k, l->what);
                p->thing = MEM_NUMERAL + l->what;
                break;
            case ASK_NAME: case ASK_DEGREE:
                l->what = (uint8_t)choose(c, MEM_NAME, 7, k.minor && l->ask == ASK_NAME ? 0x3E : 0x7E);
                l->wanted = agar_degree_name(k, l->what);
                p->thing = MEM_NAME + l->what;
                break;
            case ASK_SIGNATURE: case ASK_RELATIVE: {
                l->minor = (uint8_t)dice(p, 2);
                int pc = choose(c, l->minor ? MEM_MINOR : MEM_MAJOR, 12, 0xFFF);
                agar_home_key asked = {agar_best_name(pc, l->minor), l->minor};
                l->from = asked.root;
                l->what = (uint8_t)(agar_accidentals(asked) + 7);
                l->wanted = l->ask == ASK_RELATIVE ? agar_relative(asked).root : asked.root;
                p->thing = (l->minor ? MEM_MINOR : MEM_MAJOR) + pc;
                break;
            }
            default: {
                int pc = choose(c, MEM_NOTE, 12, 0xFFF);
                l->wanted = any_name(c, pc);
                l->what = 0;
                p->thing = MEM_NOTE + pc;
                break;
            }
        }
        if (l->ask != was_ask || l->what != was_what || l->wanted.letter != was.letter || l->wanted.shift != was.shift) break;
    }
    memset(l->found, 0, sizeof l->found);
    l->found_count = l->every = 0;
    if (l->ask == ASK_EVERY) for (int key = 0; key < LEARN_KEYS; key++) l->every += right_key(c, key);
    l->runs = p->memory.item[p->thing].run;
    l->misses = p->memory.item[p->thing].wrong;
    p->missed = false;
    if (l->ask != ASK_INTERVAL) return;
    l->from_key = (uint8_t)middle_key(c, agar_pitch_class(l->from), ASKED[l->what].up);
    if (l->from_key != NO_KEY) cue(c, c->clock + .1 * a_second(c), agar_learn_note(&c->song, l->from_key), velocity(c), .6 * a_second(c), 0);
}

static bool found(const agar_learn *l, int key) { return l->found[key / 32] >> key % 32 & 1; }

static int meant_key(agar_core *c, int from) {  // the shape from the white key, or the nearest one
    const agar_learn *l = open_now(c);
    if (l->ask == ASK_INTERVAL && l->from_key != NO_KEY) return agar_shape_key(l->from_key, ASKED[l->what].up);
    int best = NO_KEY, least = 1000;
    for (int k = 0; k < find_keys(l); k++) {
        int away = abs(k / 16 - from / 16) * 2 + abs(k % 16 - from % 16);
        if (!right_key(c, k) || found(l, k) || away >= least) continue;
        least = away;
        best = k;
    }
    return best;
}

static void find_miss(agar_core *c, int from) {
    agar_learn *l = open_now(c);
    l->blink = (uint8_t)meant_key(c, from);
    l->turn = TURN_WRONG;
    l->streak = 0;
    if (c->practice.missed) return;
    c->practice.missed = true;
    note_miss(c, c->practice.thing);
    l->runs = 0;
    l->misses = c->practice.memory.item[c->practice.thing].wrong;
}

static void start_race(agar_core *c) {
    agar_learn *l = open_now(c);
    l->race = RACE_WAITS;  // for the first answer
    l->score = 0;
    l->race_best = c->practice.memory.race[l->kind];
    ask(c);
}

static void end_race(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_learn *l = open_now(c);
    agar_practice_stop(c);
    l->race = RACE_OVER;
    l->turn = TURN_WAIT;
    l->blink = l->from_key = NO_KEY;
    if (l->score > p->memory.race[l->kind]) p->memory.race[l->kind] = l->score;
    agar_train_seen(c);
    keep(c);
    if (l->day) later(c, 4, THEN_ASK);
    agar_practice_say(c);
}

static void find_key(agar_core *c, int key) {
    agar_practice *p = &c->practice;
    agar_learn *l = open_now(c);
    if (l->turn == TURN_RIGHT || l->race == RACE_OVER) return;  // it was answered
    if (l->race == RACE_WAITS) { l->race = RACE_ON; l->from_ms = atomic_load(&c->now_ms) | 1; }
    if (!right_key(c, key)) { shake(c, key); find_miss(c, key); return; }
    if (l->ask == ASK_EVERY) {
        if (!found(l, key)) l->found_count++;
        l->found[key / 32] |= 1u << key % 32;
        if (l->blink == key) l->blink = NO_KEY;
        if (l->turn == TURN_WRONG) l->turn = TURN_YOURS;
        if (l->found_count < l->every) return;
    }
    wave(c, key);
    l->blink = NO_KEY;
    l->turn = TURN_RIGHT;
    if (!p->missed) {
        l->streak++;
        if (l->streak > p->memory.find_best) p->memory.find_best = l->streak;
        l->best = p->memory.find_best;
        note_right(c, p->thing);
        l->runs = p->memory.item[p->thing].run;
        l->score++;
    }
    later(c, l->race ? .22 : PAUSE, THEN_ASK);
}

// ---------------------------------------------------------------- Echo

static void play_phrase(agar_core *c) {
    agar_learn *l = open_now(c);
    agar_practice_stop(c);
    double second = a_second(c), beat = (second * .5 < 3 ? 2 : second * .5 < 6 ? 4 : 8) * (l->kind == 5 ? .5 : 1), so_far = 0;  // the note value nearest to half a second
    double at = c->clock + .1 * second, place = atomic_load(&c->place) + at - c->clock;
    if (atomic_load(&c->running)) at += ceil(place / 4 - 1e-6) * 4 - place;
    for (int i = 0; i < l->count; i++) {
        double length = beat * (l->kind == 3 ? c->practice.length[i] : 1);
        cue(c, at + so_far, agar_learn_note(&c->song, l->phrase[i]), velocity(c), length * .9, i);
        so_far += length;
    }
    cue(c, at + so_far, ONLY_LIGHTS, 1, 0, -1);
    l->turn = TURN_LISTEN;
    l->done = 0;
    c->practice.at = 0;
}

static void new_phrase(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_learn *l = open_now(c);
    agar_teach(&c->song, &c->lesson);
    int n = c->lesson.count, at = dice(p, 5) < 3 ? 0 : n >= 4 && dice(p, 2) ? 4 : n > 2 ? 2 : 0;
    l->phrase[0] = (uint8_t)key_in_order(&c->lesson, at);
    for (int i = 0; i < COUNT(p->length); i++) { static const float LONG_[4] = {1, 1, .5f, 2}; p->length[i] = LONG_[dice(p, 4)]; }
    if (l->kind == 1 || l->kind == 2) {  // chord notes, or any of the twelve
        int pitch = agar_learn_note(&c->song, l->phrase[0] = (uint8_t)key_in_order(&c->lesson, 0)), low = pitch;
        at = 0;
        for (int i = 1; i < l->count; i++) {
            int next, key = NO_KEY, tries = 0;
            do {
                if (l->kind == 1) { int to = 2 * (int)dice(p, (uint32_t)(n + 1) / 2 + 1); at = to > n ? n : to; next = low + path_up(&c->lesson, at); }
                else next = pitch + (int)dice(p, 9) - 4;
                key = nearest_key(&c->song, l->phrase[i - 1], next, false);  // it may be beside the grid
            } while ((next == pitch || next < low - 2 || next > low + 14 || key == NO_KEY) && ++tries < 200);
            if (key == NO_KEY) { l->count = (uint8_t)i; break; }
            l->phrase[i] = (uint8_t)key;
            pitch = next;
        }
    } else    for (int i = 1; i < l->count; i++) {
        static const int STEP[8] = {1, -1, 2, -2, 3, -3, 4, -4}, ODDS[8] = {9, 9, 4, 4, 2, 2, 1, 1};
        uint32_t odds[8], all = 0;
        for (int k = 0; k < 8; k++) {  // mostly steps, and more of the intervals that were missed
            int to = at + STEP[k], up = to < 0 || to > n ? 0 : abs(path_up(&c->lesson, to) - path_up(&c->lesson, at));
            odds[k] = !up || (k > 3 && l->count < 4) ? 0 : (uint32_t)ODDS[k] * (8 + p->memory.item[MEM_INTERVAL + up - 1].need / 8u);
            all += odds[k];
        }
        if (!all) { l->count = (uint8_t)i; break; }
        uint32_t pick = dice(p, all);
        int k = 0;
        while (pick >= odds[k]) pick -= odds[k++];
        at += STEP[k];
        l->phrase[i] = (uint8_t)key_in_order(&c->lesson, at);
    }
    l->known = l->kind != 4;
    p->tries = 0;
    p->missed = false;
    play_phrase(c);
}

static void echo_key(agar_core *c, int key, int note) {
    agar_practice *p = &c->practice;
    agar_learn *l = open_now(c);
    if (l->turn == TURN_LISTEN || l->turn == TURN_RIGHT || p->then) return;
    int meant = agar_learn_note(&c->song, l->phrase[p->at]);
    if (!p->at) p->shift = mod(note - meant, 12) ? 0 : note - meant;  // any octave will do
    if (note != meant + p->shift) {
        int before = p->at ? agar_learn_note(&c->song, l->phrase[p->at - 1]) : meant, far = clamp(abs(meant - before), 0, 12);
        shake(c, key);
        l->known |= (uint16_t)(1u << p->at);
        l->turn = TURN_WRONG;
        l->streak = 0;
        p->missed = true;
        p->wins = 0;
        if (!p->tries && far) note_miss(c, MEM_INTERVAL + far - 1);
        if (++p->tries >= 3 && l->count > 2) l->count--;  // a shorter one is next
        later(c, 1, p->tries >= 3 ? THEN_PHRASE : THEN_LISTEN);
        return;
    }
    l->turn = TURN_YOURS;
    l->done = (uint8_t)++p->at;
    if (p->at < l->count) return;
    wave(c, key);
    l->turn = TURN_RIGHT;
    l->streak++;
    if (!p->tries) for (int i = 1; i < l->count; i++) {
        int far = abs(agar_learn_note(&c->song, l->phrase[i]) - agar_learn_note(&c->song, l->phrase[i - 1]));
        if (far) note_right(c, MEM_INTERVAL + clamp(far, 1, 12) - 1);
    }
    if (l->count > p->memory.echo_best) { p->memory.echo_best = l->count; keep(c); }
    l->best = p->memory.echo_best;
    if (++p->wins >= 2 && l->count < 12) { l->count++; p->wins = 0; }
    later(c, PAUSE, THEN_PHRASE);
}

// ---------------------------------------------------------------- Follow the chords

static int chords_now(const agar_song *s, agar_chord out[16]) {
    agar_home_key k = agar_key_of(s, s->learn.track);
    return agar_read_chords(k, agar_chords_to_follow(k, s->learn.kind), out, 16);
}
static bool fits(const agar_chord *h, int note) {
    for (int i = 0; i < h->count; i++) if (agar_pitch_class(h->note[i]) == mod(note, 12)) return true;
    return false;
}

static void begin_follow(agar_core *c) {
    agar_learn *l = open_now(c);
    agar_practice_stop(c);
    l->now = -1;
    l->notes = l->fits = l->last_notes = l->last_fits = 0;
    l->done = 0;
    l->turn = TURN_YOURS;
    c->practice.landed = true;
    c->practice.last_line = 60;
    c->practice.change_at = agar_next_bar(c);
    cue(c, c->practice.change_at, NEXT_CHORD, 1, 0, -1);
}

// The next chord begins now. Everything it plays is planned here, up to the one after it.
static void next_chord(agar_core *c, double at) {
    agar_practice *p = &c->practice;
    agar_learn *l = open_now(c);
    agar_chord all[16];
    int n = chords_now(&c->song, all);
    if (l->mode != LEARN_FOLLOW || !n) return;
    l->now = (int8_t)((l->now + 1) % n);
    l->now_ms = atomic_load(&c->now_ms) | 1;
    if (!l->now && l->done) {  // once around
        l->last_notes = l->notes;
        l->last_fits = l->fits;
        if (l->notes >= 8 && l->fits * 100 / l->notes > p->memory.follow_best) { p->memory.follow_best = (uint16_t)(l->fits * 100 / l->notes); keep(c); }
        l->best = p->memory.follow_best;
        l->notes = l->fits = 0;
        if (p->line == 2) p->line = 0;
    }
    l->done = 1;
    if (!l->now && p->line == 1) p->line = 2;
    const agar_chord *h = &all[l->now], *next = &all[(l->now + 1) % n];
    bool twelve = agar_twelve_bars(agar_key_of(&c->song, l->track), l->kind);
    int bars = !twelve && a_second(c) * 3 > 16 ? 2 : 1;
    double length = bars * 16, place = atomic_load(&c->place) + at - c->clock;
    if (atomic_load(&c->running)) {  // the bar line may have moved since
        double end = round((place + length) / 16) * 16;
        length = end - place < length / 2 ? end - place + 16 : end - place;
    }
    int root = agar_pitch_class(h->root), loud = velocity(c);
    for (int b = 0; b < bars; b++) {
        double from = at + b * 16;
        cue(c, from, 36 + root, loud - 14, 15, -1);
        for (int i = 0; i < h->count; i++) {
            int note = 53 + mod(agar_pitch_class(h->note[i]) - 5, 12);  // F3 to E4, so the chords move in small steps
            cue(c, from, note, loud - 30, 7.6, -1);
            cue(c, from + 8, note, loud - 38, 7.2, -1);
        }
    }
    if (p->line == 2) {  // Agar solos: the 3rd first, then around the chord, then a step from the next 3rd
        unsigned scale = 0;
        agar_home_key k = agar_key_of(&c->song, l->track);
        for (int i = 0; i < 7; i++) scale |= 1u << agar_pitch_class(agar_degree_name(k, i));
        int beats = (int)(length / 4);
        for (int i = 0; i < beats; i++) {
            const agar_chord *to = i == beats - 1 ? next : h;
            int want = agar_pitch_class(to->note[i == beats - 1 ? 1 : (1 + i) % h->count]), note = p->last_line - 6 + mod(want - p->last_line + 6, 12);
            while (note < 57) note += 12;
            while (note > 76) note -= 12;
            if (i == beats - 1) note = agar_nearest(note + (note < p->last_line ? 1 : -1), (uint16_t)scale);
            int key = nearest_key(&c->song, l->line == NO_KEY ? 40 : l->line, note, false);
            cue(c, at + i * 4, note, loud + 4, 3.7, key == NO_KEY ? -1 : key);
            p->last_line = note;
        }
    }
    p->change_at = at + length;
    p->landed = false;
    cue(c, p->change_at, NEXT_CHORD, 1, 0, -1);
    agar_practice_say(c);
}

static void stay_on_the_bar(agar_core *c) {  // AUM was started, or jumped: the next change moves to a bar line again
    agar_practice *p = &c->practice;
    double end = atomic_load(&c->place) + p->change_at - c->clock, off = end - round(end / 16) * 16;
    if (!atomic_load(&c->running) || fabs(off) < .02 || p->cue_at == p->cues) return;
    p->change_at -= off;
    if (p->change_at < c->clock + 2) p->change_at += 16;
    p->cues--;  // the change itself comes last
    while (p->cues > p->cue_at && p->cue[p->cues - 1].at >= p->change_at) p->cues--;
    cue(c, p->change_at, NEXT_CHORD, 1, 0, -1);
}

static void follow_key(agar_core *c, int key, int note) {
    agar_practice *p = &c->practice;
    agar_learn *l = open_now(c);
    agar_chord all[16];
    int n = chords_now(&c->song, all);
    if (!n || l->now < 0 || p->line == 2) return;
    bool early = p->change_at - c->clock < 2;  // a little before the change it belongs to the next chord
    bool good = fits(&all[l->now], note) || (early && fits(&all[(l->now + 1) % n], note));
    l->notes++;
    l->fits = (uint16_t)(l->fits + good);
    if (!p->landed && good) wave(c, key);  // the first note after a change is the one that counts most
    p->landed = true;
}

// ---------------------------------------------------------------- opening, closing, and the keys that do it

static void take_basis(agar_core *c, int out[7]) {
    const agar_song *s = &c->song;
    const agar_track *t = &s->p.t[s->learn.mode == LEARN_FOLLOW ? s->learn.track : s->cur];
    out[0] = s->learn.mode == LEARN_FOLLOW ? 0 : s->cur;
    out[1] = t->v[AP_SCALE];
    out[2] = t->v[AP_ROOT];
    out[3] = (int)agar_scale(t);
    out[4] = s->lights;
    out[5] = s->place;
    out[6] = s->keys_octave;
}

static void begin(agar_core *c) {
    agar_learn *l = open_now(c);
    take_basis(c, c->practice.basis);
    if (l->mode != LEARN_FOLLOW) l->track = (uint8_t)c->song.cur;
    switch (l->mode) {
        case LEARN_FADE: begin_fade(c); break;
        case LEARN_FIND: l->best = c->practice.memory.find_best; if (l->race) start_race(c); else ask(c); break;
        case LEARN_ECHO: l->best = c->practice.memory.echo_best; if (l->count < 2) l->count = 3; new_phrase(c); break;
        case LEARN_FOLLOW: l->best = c->practice.memory.follow_best; begin_follow(c); break;
        case LEARN_HEAR: case LEARN_NAME: case LEARN_BUILD: case LEARN_GAME: case LEARN_SEEK: agar_ear_begin(c); break;
        default: break;
    }
}

static void open_item(agar_core *c, int mode, int item) {
    agar_song *s = &c->song;
    agar_learn *l = open_now(c);
    agar_practice *p = &c->practice;
    if (agar_train_open(c, mode, item)) return;
    if (!p->day.steps) p->day.day = 0;  // something else was opened: the day waits
    bool race = mode == LEARN_RACE;
    if (race) mode = LEARN_FIND;
    agar_practice_stop(c);
    int back = l->mode ? l->back : s->view;
    memset(l, 0, sizeof *l);
    l->back = (uint8_t)back;
    l->now = -1;
    l->wave = l->shake = l->blink = l->from_key = l->line = NO_KEY;
    l->race = race;
    if (p->day.day) agar_train_copy(c);
    if (agar_exercise(mode) && !agar_levels(mode, item)) { mode = LEARN_LIST; item = LIST_MAP; }  // there is no such exercise
    if (mode <= LEARN_OFF || mode >= LEARN_MODES) {
        s->view = back;
        snprintf(s->title, sizeof s->title, "%s", s->view == AV_KEYS ? "Keys" : "The map is closed");
        snprintf(s->detail, sizeof s->detail, "%s", s->view == AV_KEYS ? "The scale is yours to play" : "");
        c->dirty = true;
        return;
    }
    if (s->view != AV_KEYS) {
        s->view = AV_KEYS;
        s->step = -1;
        s->more_steps = 0;
        s->more_tracks = 0;
    }
    if (s->latch == LATCH_CTRL) s->latch = LATCH_NONE;
    p->rng ^= (uint32_t)(c->now * 1000) * 2654435761u;  // another order of questions every time
    l->mode = (uint8_t)mode;
    l->track = (uint8_t)s->cur;
    l->item = (uint8_t)(mode == LEARN_PAGE ? mod(item, agar_pages()) : mode == LEARN_LIST ? p->memory.last_page : 0);
    l->kind = (uint8_t)(mode == LEARN_FIND ? clamp(item, 0, AGAR_FIND_KINDS - 1) : mode == LEARN_FOLLOW ? mod(item, AGAR_KINDS) : mode == LEARN_FADE || mode == LEARN_ECHO ? mod(item, AGAR_WAYS) : agar_exercise(mode) ? clamp(item, 0, AGAR_SUBJECTS - 1) : mode == LEARN_LIST ? clamp(item, 0, LIST_TRAIN) : 0);
    if (mode == LEARN_PAGE && (p->memory.last_page != l->item + 1 || !(p->memory.read[l->item / 32] >> l->item % 32 & 1))) {
        p->memory.last_page = (uint8_t)(l->item + 1);
        p->memory.read[l->item / 32] |= 1u << l->item % 32;
        keep(c);
    }
    begin(c);
    agar_practice_say(c);
}

void agar_open_item(agar_core *c, int mode, int item) { open_item(c, mode, item); }

static bool turn_over(agar_core *c) {  // true: the next question isn't asked here
    const agar_learn *l = open_now(c);
    if (l->race && l->race != RACE_OVER) return false;  // all of a race is one turn
    return agar_train_turn(c, l->turn == TURN_RIGHT && !c->practice.missed);
}

static void go_on(agar_core *c) {  // Next
    agar_practice *p = &c->practice;
    agar_learn *l = open_now(c);
    if (l->day && l->between) { agar_train_go_on(c); return; }
    switch (l->mode) {
        case LEARN_LIST:
            if (l->kind != LIST_TRAIN) open_item(c, LEARN_PAGE, p->memory.last_page ? p->memory.last_page - 1 : 0);  // where you were
            else {
                int at = p->memory.at.day - 1, course = clamp(at, 0, AGAR_TODAY - 1) / AGAR_DAYS;
                bool goes_on = at >= 0 && at < AGAR_TODAY, done = goes_on && p->memory.days[course] >> at % AGAR_DAYS & 1;
                if (done && agar_next_day(&p->memory, course) < AGAR_DAYS) at = course * AGAR_DAYS + agar_next_day(&p->memory, course);  // the next one of the same course
                else if (!goes_on || done) at = AGAR_TODAY;
                open_item(c, LEARN_DAY, at);
            }
            break;
        case LEARN_PAGE:
            if (l->example + 1 < agar_page_examples(&c->song, l->item)) l->example++;
            else if (agar_train_turn(c, true)) return;
            else open_item(c, LEARN_PAGE, l->item + 1);
            show_example(c);
            break;
        case LEARN_FADE:
            agar_practice_stop(c);
            if (agar_train_turn(c, false)) return;
            p->stage = clamp(p->stage + 1, 0, last_stage(c));
            put_out(c);
            p->at = 0;
            l->blink = NO_KEY;
            l->turn = TURN_WAIT;
            l->back_on = 0;
            l->tenths = 0;
            break;
        case LEARN_FIND:
            if (l->race && (!l->day || l->race != RACE_OVER)) { agar_practice_stop(c); start_race(c); break; }  // once more
            if (turn_over(c)) return;
            agar_practice_stop(c);
            ask(c);
            break;
        case LEARN_ECHO: if (turn_over(c)) return; new_phrase(c); break;
        case LEARN_HEAR: case LEARN_NAME: case LEARN_BUILD: case LEARN_GAME: case LEARN_SEEK: if (turn_over(c)) return; agar_practice_stop(c); agar_ear_ask(c); break;
        default: open_item(c, LEARN_FOLLOW, l->kind + 1); break;
    }
    agar_practice_say(c);
}

static void show_me(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_learn *l = open_now(c);
    if (l->day && l->between) return;
    switch (l->mode) {
        case LEARN_PAGE: show_example(c); break;
        case LEARN_FADE: fade_show(c); break;
        case LEARN_FIND: if (l->turn != TURN_RIGHT && l->race != RACE_OVER) find_miss(c, l->from_key == NO_KEY ? 55 : l->from_key); break;
        case LEARN_ECHO: play_phrase(c); break;
        case LEARN_HEAR: case LEARN_NAME: case LEARN_BUILD: case LEARN_GAME: case LEARN_SEEK: agar_ear_show(c); break;
        default:
            if (p->cue_at == p->cues) begin_follow(c);
            p->line = p->line ? 0 : 1;
            break;
    }
    agar_practice_say(c);
}

static bool listed(agar_core *c, int key, int *mode, int *item) {  // what this key of the map opens
    agar_field all[AGAR_FIELDS];
    int n = agar_list_fields(&c->song, &c->practice.memory, all);
    for (int i = 0; i < n; i++) {
        if (key < all[i].key || key >= all[i].key + all[i].wide) continue;
        *mode = all[i].mode;
        *item = all[i].item;
        return true;
    }
    return false;
}

bool agar_practice_key(agar_core *c, int key, int note) {
    int mode, item;
    if (!open_now(c)->mode) return false;
    if (open_now(c)->mode == LEARN_LIST) {
        if (listed(c, key, &mode, &item)) open_item(c, mode, item);
        return true;
    }
    if (open_now(c)->day && open_now(c)->between) {  // on the way to the next part. Keys that play still play
        if (agar_exercise(open_now(c)->mode) && key >= 80 && key < EAR_AGAIN) agar_train_open(c, LEARN_PART, key - 80);
        return agar_no_note(open_now(c), key);
    }
    if (open_now(c)->race && key >= 80) { if (open_now(c)->race == RACE_OVER) { agar_practice_stop(c); start_race(c); agar_practice_say(c); } return true; }
    if (!agar_exercise(open_now(c)->mode) && (note < 0 || note > 127)) return false;
    switch (open_now(c)->mode) {
        case LEARN_FADE: fade_key(c, key, note); break;
        case LEARN_FIND: find_key(c, key); break;
        case LEARN_ECHO: echo_key(c, key, note); break;
        case LEARN_FOLLOW: follow_key(c, key, note); return false;
        case LEARN_HEAR: case LEARN_NAME: case LEARN_BUILD: case LEARN_GAME: case LEARN_SEEK: return agar_ear_key(c, key, note);
        default: return false;
    }
    agar_practice_say(c);
    return false;
}

bool agar_practice_control(agar_core *c, int x) {
    int mode = open_now(c)->mode;
    if (x == K_NEXT && mode) go_on(c);
    else if (x == K_SHOW && mode == LEARN_LIST) open_item(c, LEARN_LIST, open_now(c)->kind ? LIST_MAP : LIST_TRAIN);
    else if (x == K_SHOW && mode > LEARN_LIST) show_me(c);
    else return false;
    return true;
}

bool agar_practice_do(agar_core *c, int command, int value) {
    agar_learn *l = open_now(c);
    if (command == AGAR_DO_LEARN) { open_item(c, value >> 8, value & 0xFF); return true; }  // LEARN_LIST with 0: the map
    if (command == AGAR_DO_NEXT) { if (l->mode) go_on(c); return true; }
    if (command != AGAR_DO_SHOW) return false;
    if (l->mode <= LEARN_LIST) return true;
    if (l->mode == LEARN_PAGE && value >= 0) l->example = (uint8_t)clamp(value, 0, agar_page_examples(&c->song, l->item) - 1);
    show_me(c);
    return true;
}

void agar_practice_loaded(agar_core *c) {
    agar_practice_stop(c);
    c->practice.day.day = 0;
    memset(open_now(c), 0, sizeof(agar_learn));
}

void agar_practice_tick(agar_core *c) {
    agar_practice *p = &c->practice;
    agar_learn *l = open_now(c);
    int ready = 1, basis[7];
    if (atomic_compare_exchange_strong(&p->bringing, &ready, 2)) {
        memcpy(&p->memory, &p->brought, sizeof p->memory);
        atomic_store(&p->bringing, 0);
        p->memory.date = 0;
        keep(c);
    }
    int date = atomic_load(&p->date);
    if (date != p->memory.date) { p->memory.date = (uint16_t)date; keep(c); c->dirty = true; }  // another day has begun
    if (!l->mode) return;
    if (c->song.view != AV_KEYS) { agar_practice_loaded(c); return; }  // the page was left
    if (c->panic) agar_practice_stop(c);

    // Another key, track or layout under it.
    take_basis(c, basis);
    if (memcmp(basis, p->basis, sizeof basis)) {
        bool tune = memcmp(basis, p->basis, 4 * sizeof *basis) != 0, layout = basis[4] != p->basis[4], moved = basis[5] != p->basis[5] || basis[6] != p->basis[6];
        memcpy(p->basis, basis, sizeof basis);
        bool again = l->mode == LEARN_FADE ? tune || layout : l->mode == LEARN_ECHO ? tune || layout || moved : l->mode > LEARN_PAGE && (tune || (l->mode == LEARN_HEAR && l->kind == ABOUT_NOTES && moved));
        if (l->between) again = false;  // the next part begins with the new key anyway
        if (again || (l->mode == LEARN_PAGE && (tune || moved))) agar_practice_stop(c);
        if (l->mode == LEARN_PAGE && l->example >= agar_page_examples(&c->song, l->item)) l->example = 0;
        l->blink = moved || again ? NO_KEY : l->blink;
        if (l->mode == LEARN_FADE && moved) { agar_teach(&c->song, &c->lesson); p->at = 0; }
        if (again) { begin(c); agar_practice_say(c); }
        else if (l->mode == LEARN_PAGE && tune) agar_practice_say(c);
        c->dirty = true;
    }

    if (l->race == RACE_ON && (int)(atomic_load(&c->now_ms) - l->from_ms) >= AGAR_RACE_MS) end_race(c);
    if (p->then && c->now >= p->after) {
        int then = p->then;
        p->then = THEN_NOTHING;
        if (then == THEN_PART) { agar_train_go_on(c); return; }
        if ((then == THEN_ASK || then == THEN_PHRASE || then == THEN_HEAR) && turn_over(c)) return;
        if (then == THEN_ASK) ask(c);
        if (then == THEN_PHRASE) new_phrase(c);
        if (then == THEN_LISTEN) play_phrase(c);
        if (then == THEN_HEAR) agar_ear_ask(c);
        if (then == THEN_AGAIN) agar_ear_play(c);
        if (then == THEN_GONE) l->gone = true;
        if (then == THEN_LATE) agar_see_late(c);
        if (then == THEN_SHUT) agar_play_shut(c);
        agar_practice_say(c);
    }

    double at = c->clock - p->rhythm_from;
    for (int i = 0; i < AGAR_LANES; i++) {
        const agar_lane *n = &p->lane[i];
        bool here = i < p->lanes && at >= n->from && at < n->to;
        atomic_store(&p->column[i], (uint8_t)(here ? (int)((at - n->from) / n->step + 1e-6) % n->length : NO_KEY));
    }
    if (l->mode == LEARN_FOLLOW) stay_on_the_bar(c);
    bool chords = l->mode == LEARN_FOLLOW && p->cue_at < p->cues;
    atomic_store(&p->beats_left, chords ? clamp((int)ceil((p->change_at - c->clock) / 4 - 1e-6), 1, 99) : 0);
    agar_play_tick(c);
}

// ---------------------------------------------------------------- words

static const struct { const char *name, *about; } FADE_WAYS[AGAR_WAYS] = {{"Up and down", "Up and back down"}, {"In 3rds", "1 3, 2 4, 3 5, up and back down"}, {"Groups of three", "1 2 3, 2 3 4, 3 4 5, up and back down"}, {"Groups of four", "1 2 3 4, 2 3 4 5, up and back down"}, {"Chord notes", "Only every other note, up and back down"}, {"From the top", "Down and back up"}};
static const char *const ECHO_WAYS[AGAR_WAYS] = {"Notes of the scale", "Chord notes", "All twelve notes", "Long and short notes", "Without the first light", "Quick"};
static const struct { const char *name, *about; int hue; } GAMES[AGAR_GAMES] = {
    {"Fade", "Play the scale up and down. When it is clean, lights go out. A slip brings some back. The goal is to play it in the dark.", 2},
    {"Praxis", "Petri asks, you answer on the grid. What you miss comes back more often.", 9},
    {"Echo", "Petri plays a phrase and lights only its first note. Play it back. It gets longer.", 10},
    {"Follow the chords", "Petri plays a progression. The lights show the notes of each chord while it lasts. Play over it.", 12},
    {"Akroāsthai", "Petri plays something, you say what it was. It gets harder as fast as you get it right.", 9},
    {"Onomazein", "Keys light up, or notes on a staff. You say what they are.", 14},
    {"Synthesis", "You play all of its notes yourself. In any octave.", 6},
    {"Paizein", "A game against the clock, or in time with the music.", 5}, {"Praxis", "Petri asks, you press it. In any octave.", 9}};
static int game(int mode) { return clamp(mode - LEARN_FADE, 0, AGAR_GAMES - 1); }
const char *agar_game_name(int mode) { return GAMES[game(mode)].name; }
const char *agar_game_about(int mode) { return GAMES[game(mode)].about; }
int agar_game_hue(int mode) { return GAMES[game(mode)].hue; }

const char *agar_kind_name(const agar_song *s, int mode, int kind, char out[40]) {
    out[0] = 0;
    if (mode == LEARN_FIND) snprintf(out, 40, "%s", agar_subject(kind < AGAR_FIND_KINDS - 1 ? kind : ABOUT_EVERYTHING));
    if (agar_exercise(mode)) snprintf(out, 40, "%s", agar_subject(kind));
    if (mode == LEARN_FADE) snprintf(out, 40, "%s", FADE_WAYS[mod(kind, AGAR_WAYS)].name);
    if (mode == LEARN_ECHO) snprintf(out, 40, "%s", ECHO_WAYS[mod(kind, AGAR_WAYS)]);
    if (mode != LEARN_FOLLOW) return out;
    agar_home_key k = agar_key_of(s, s->learn.mode == LEARN_FOLLOW ? s->learn.track : s->cur);
    if (kind == 14 && !k.minor) snprintf(out, 40, "ii V, iii vi, ii V I");
    else if (kind == 15 - k.minor) snprintf(out, 40, "All seven, in 4ths");
    else if (!agar_twelve_bars(k, kind)) snprintf(out, 40, "%s", agar_chords_to_follow(k, kind));
    else snprintf(out, 40, "%s", k.minor && kind == 6 ? "Minor blues" : "12-bar blues");
    return out;
}

int agar_kinds(int mode) { return mode == LEARN_FIND ? AGAR_FIND_KINDS : mode == LEARN_FOLLOW ? AGAR_KINDS : mode == LEARN_FADE || mode == LEARN_ECHO ? AGAR_WAYS : 0; }
int agar_job_color(int job) { return job >= 0 && job < 4 ? agar_interval_color((const char *[]){"R", "M3", "P5", "m7"}[job]) : 0; }

static void seconds(int tenths, char out[12]) { snprintf(out, 12, "%d.%d", tenths / 10, tenths % 10); }
#define ASK(...) snprintf(w->ask, sizeof w->ask, __VA_ARGS__)
#define TELL(...) snprintf(w->tell, sizeof w->tell, __VA_ARGS__)
#define FACTS(...) snprintf(w->facts, sizeof w->facts, __VA_ARGS__)

static void fade_words(const agar_song *s, agar_words *w) {
    const agar_learn *l = &s->learn;
    agar_lesson t;
    char now[12], best[12];
    agar_teach(s, &t);
    const char *root = t.note[0].up ? AGAR_NOTE_NAMES[our_track(s)->v[AP_ROOT]] : t.note[0].name;
    int n = t.count;
    bool dark = !l->lights;
    seconds(l->tenths, now);
    seconds(l->tenths && (l->tenths < l->before || !l->before) ? l->tenths : l->before, best);
    if (l->kind) ASK("%s: %s", t.title, FADE_WAYS[l->kind % AGAR_WAYS].name); else ASK("%s", t.title);
    if (l->turn == TURN_LISTEN) TELL("Listen and watch");
    else if (l->turn == TURN_WRONG && !l->slips) TELL("Start on %s. It blinks", root);
    else if (l->turn == TURN_WRONG) TELL("The blinking key is next.%s", l->back_on ? " Some lights are back" : "");
    else if (l->turn == TURN_RIGHT && dark && l->in_dark) TELL("In the dark: %d in a row, %s seconds", l->in_dark, now);
    else if (l->turn == TURN_RIGHT && dark) TELL("Clean, %s seconds. All lights are out. Go on", now);
    else if (l->turn == TURN_RIGHT) TELL("Clean, %s seconds. %d note%s still lit. Go on", now, l->lights, l->lights > 1 ? "s" : "");
    else if (l->turn == TURN_YOURS) TELL("%s", l->slips ? "Go on to the end" : FADE_WAYS[l->kind % AGAR_WAYS].about);
    else if (l->kind) TELL("Start on any %s%s. %s", root, l->kind == 5 ? " that has room below it" : "", FADE_WAYS[l->kind % AGAR_WAYS].about);
    else TELL("Start on any %s, up to %s and back down", root, n < t.count ? t.note[4].name : "the next one");
    if (dark && l->in_dark > 2 && t.count == 7) {  // time for the next key: a 5th up
        agar_home_key k = agar_key_of(s, l->track);
        char key[16];
        k.root = agar_best_name(mod(agar_pitch_class(k.root) + 7, 12), k.minor);
        agar_key_name(k, key);
        FACTS("You know this one by hand. Next on the circle of fifths: %s", key);
    } else if (l->tenths && l->before && l->tenths < l->before) FACTS("%d.%d seconds faster than before. Clean in a row: %d", (l->before - l->tenths) / 10, (l->before - l->tenths) % 10, l->streak);
    else if (l->tenths || l->before) FACTS("Fastest: %s seconds. Clean in a row: %d", best, l->streak);
    else FACTS("Clean in a row: %d", l->streak);
}

static void find_words(const agar_song *s, agar_words *w) {
    static const char *const NUMERALS[2][7] = {{"I", "ii", "iii", "IV", "V", "vi", "vii\u00B0"}, {"i", "ii\u00B0", "III", "iv", "v", "VI", "VII"}};
    const agar_learn *l = &s->learn;
    char from[5], wanted[5], key[16], shape[32], signs[24], about[96] = "";
    agar_spell(l->from, from);
    agar_spell(l->wanted, wanted);
    agar_key_name((agar_home_key){l->from, l->minor == 1}, key);
    int what = l->what;
    switch (l->ask) {
        case ASK_NOTE: ASK("Find %s", wanted); break;
        case ASK_EVERY: ASK("Find every %s", wanted); snprintf(about, sizeof about, "%d of %d", l->found_count, l->every); break;
        case ASK_INTERVAL:
            what = clamp(what, 0, COUNT(ASKED) - 1);
            ASK("Find the %s of %s", ASKED[what].name, from);
            agar_shape(ASKED[what].up, shape);
            snprintf(about, sizeof about, "%s, %d half step%s, %s", ASKED[what].full, ASKED[what].up, ASKED[what].up > 1 ? "s" : "", shape);
            break;
        case ASK_CHORD:
            if (l->minor == 2) ASK("Find the %s of %s7", JOBS[what & 3], from); else ASK("Find the %s of %s%s", JOBS[what & 3], key, (what & 3) == 3 ? " 7" : "");
            agar_shape(CHORD_UP[l->minor % 3][what & 3], shape);
            snprintf(about, sizeof about, "%d half steps above %s, %s", CHORD_UP[l->minor % 3][what & 3], from, shape);
            break;
        case ASK_NUMERAL: ASK("Find the root of %s in %s", NUMERALS[l->minor & 1][what % 7], key); snprintf(about, sizeof about, "note %d of the scale", what % 7 + 1); break;
        case ASK_NAME: ASK("Find the %s of %s", NAMES[what % 7], key); snprintf(about, sizeof about, "note %d of the scale", what % 7 + 1); break;
        case ASK_DEGREE: ASK("Find the %s note of %s", (const char *[]){"1st", "2nd", "3rd", "4th", "5th", "6th", "7th"}[what % 7], key); snprintf(about, sizeof about, "the %s", NAMES[what % 7]); break;
        case ASK_RELATIVE: ASK("Find the relative %s of %s", l->minor ? "major" : "minor", key); snprintf(about, sizeof about, "3 half steps %s %s", l->minor ? "above" : "below", from); break;
        default:
            what -= 7;
            if (what) snprintf(signs, sizeof signs, "%d %s%s", abs(what), what > 0 ? "sharp" : "flat", abs(what) > 1 ? "s" : ""); else snprintf(signs, sizeof signs, "no sharps or flats");
            ASK("Which %s key has %s?", l->minor ? "minor" : "major", signs);
            break;
    }
    if (l->turn == TURN_RIGHT) TELL("%s%s%s", wanted, about[0] ? ": " : "", l->ask == ASK_EVERY ? "all of them" : about);
    else if (l->turn == TURN_WRONG) TELL("The blinking key is %s%s%s", wanted, about[0] ? ": " : "", about);
    else if (l->ask == ASK_INTERVAL) TELL("The white key is %s", from);
    else TELL("%s", l->ask == ASK_EVERY ? about : "Any octave");
    if (l->turn == TURN_RIGHT && l->misses && l->runs > 1) FACTS("Right %d times in a row now. You missed it %d time%s before", l->runs, l->misses, l->misses > 1 ? "s" : "");
    else FACTS("In a row: %d. Most so far: %d", l->streak, l->best);
    if (l->race != RACE_OVER) return;
    ASK("%d right", l->score);
    TELL("%s", l->score > l->race_best ? l->race_best ? "That is a new best" : "That is your first one" : l->score == l->race_best && l->score ? "As good as your best" : "Next is another race");
    FACTS("In 60 seconds. Best: %d", l->score > l->race_best ? l->score : l->race_best);
}

static void echo_words(const agar_song *s, agar_words *w) {
    const agar_learn *l = &s->learn;
    if (l->turn == TURN_LISTEN) { ASK("Listen"); TELL("%d notes", l->count); }
    else if (l->turn == TURN_RIGHT) { ASK("That was it"); TELL("Next: %d notes", l->count); }
    else if (l->turn == TURN_WRONG) { ASK("Listen again"); TELL("The note you missed is lit now"); }
    else { ASK("Your turn"); TELL("%d of %d. %s", l->done, l->count, l->done ? "Go on" : l->known ? "Start on a lit key" : "Find the first note by ear"); }
    FACTS("In a row: %d. Longest: %d notes", l->streak, l->best);
}

static void follow_words(const agar_song *s, agar_words *w) {
    const agar_learn *l = &s->learn;
    agar_chord all[16];
    char kind[40], key[16];
    int n = chords_now(s, all);
    agar_key_name(agar_key_of(s, l->track), key);
    ASK("%s", l->now >= 0 && l->now < n ? all[l->now].name : "Follow the chords");
    if (agar_twelve_bars(agar_key_of(s, l->track), l->kind)) *strchr(key, ' ') = 0;  // a blues is neither
    TELL("%s in %s", agar_kind_name(s, LEARN_FOLLOW, l->kind, kind), key);
    if (l->last_notes) FACTS("Last time around: %d of %d notes were in the chord. Best: %d%%", l->last_fits, l->last_notes, l->best);
    else FACTS("Yellow is the root of the chord, pink the 3rd, light blue the 5th, green the 7th");
}

void agar_practice_words(const agar_song *s, agar_words *w) {
    const agar_learn *l = &s->learn;
    char title[48], text[400], page[64];
    memset(w, 0, sizeof *w);
    switch (l->mode) {
        case LEARN_LIST:
            if (l->kind == LIST_TRAIN && l->between) {  // a day is done
                agar_day_name(&(agar_learn){.day = l->between}, page);
                ASK("%s is done", page);
                int all = l->between - 1;
                if (l->asked) TELL("%d of %d right at once", l->right, l->asked); else TELL("Every part of it");
                if (all < AGAR_TODAY && all % AGAR_DAYS < AGAR_DAYS - 1) snprintf(w->tell + strlen(w->tell), sizeof w->tell - strlen(w->tell), ". Then day %d: %s", all % AGAR_DAYS + 2, agar_day(all / AGAR_DAYS, all % AGAR_DAYS + 1, NULL, NULL));
            } else if (l->kind == LIST_TRAIN) { ASK("Train"); TELL("Today, or a day of a course. Next goes on where you stopped"); }
            else if (l->kind == LIST_CHORDS) { ASK("Follow the chords, or land on them"); TELL("Tap the ones to play over. Or the game below them"); }
            else if (l->kind == LIST_FADE) { ASK("Fade"); TELL("Play the scale while its lights go out. Tap how you want to play it"); }
            else if (l->kind == LIST_ECHO) { ASK("Echo"); TELL("Petri plays a phrase, you play it back. Tap what it is made of"); }
            else if (l->kind) { ASK("%s, the pages", agar_subject(l->kind - LIST_PAGES)); TELL("Tap one. Bright ones you have read. Hold Petri for the map"); }
            else { ASK("Map"); TELL("A subject in every column, something to do in every row. Petri closes it"); }
            break;
        case LEARN_PAGE:
            agar_page_words(s, l->item, -1, page, text);
            agar_page_words(s, l->item, l->example, title, text);
            ASK("%s: %s", page, title);
            TELL("%s", text);
            break;
        case LEARN_FADE: fade_words(s, w); break;
        case LEARN_FIND: find_words(s, w); break;
        case LEARN_ECHO: echo_words(s, w); break;
        case LEARN_FOLLOW: follow_words(s, w); break;
        case LEARN_HEAR: case LEARN_NAME: case LEARN_BUILD: case LEARN_GAME: case LEARN_SEEK: agar_ear_words(s, w); break;
        default: break;
    }
    if (!l->day || !l->between) return;
    for (int i = 1; i <= l->tasks; i++) {  // which one opens now
        int next = (l->task + i) % l->tasks;
        if (l->over >> next & 1) continue;
        ASK("Part %d is done", l->task + 1);
        agar_task_name(&l->plan[next], page);
        TELL("Now %s", page);
        break;
    }
}

bool agar_memory_weak(const agar_memory *m, char *out, size_t size) {
    static const char *const NUMERALS[7] = {"I", "ii", "iii", "IV", "V", "vi", "vii"};
    int best[4] = {-1, -1, -1, -1};
    size_t at = 0;
    out[0] = 0;
    for (int i = 0; i < MEM_ITEMS; i++) {
        if (m->item[i].need < 60) continue;
        int k = 4;
        while (k > 0 && (best[k - 1] < 0 || m->item[best[k - 1]].need < m->item[i].need)) { if (k < 4) best[k] = best[k - 1]; k--; }
        if (k < 4) best[k] = i;
    }
    for (int k = 0; k < 4 && best[k] >= 0; k++) {
        char name[32], root[5];
        int i = best[k];
        if (i < MEM_NOTE) snprintf(name, sizeof name, "%s", i == 11 ? "octave" : ASKED[i].name);
        else if (i < MEM_MAJOR) snprintf(name, sizeof name, "%s", AGAR_NOTE_NAMES[i - MEM_NOTE]);
        else if (i < MEM_NAME) { bool minor = i >= MEM_MINOR; agar_spell(agar_best_name(i - (minor ? MEM_MINOR : MEM_MAJOR), minor), root); snprintf(name, sizeof name, "%s %s", root, minor ? "minor" : "major"); }
        else if (i >= EAR_NOTE) agar_ear_item(i, name);
        else snprintf(name, sizeof name, "%s", i < MEM_NUMERAL ? NAMES[i - MEM_NAME] : NUMERALS[i - MEM_NUMERAL]);
        int n = snprintf(out + at, size - at, "%s%s", at ? ", " : "", name);
        if (n < 0 || (size_t)n >= size - at) break;
        at += (size_t)n;
    }
    return at > 0;
}

// ---------------------------------------------------------------- lights

static void blank(agar_cell *k) { k->color = 0; k->under[0] = 0; }
static void put_cell(agar_cell *k, uint8_t color, const char *label, const char *under) {
    k->color = color;
    snprintf(k->label, sizeof k->label, "%s", label);
    snprintf(k->under, sizeof k->under, "%s", under);
}
void agar_put_cell(agar_cell *k, uint8_t color, const char *label, const char *under) { put_cell(k, color, label, under); }

static void list_view(agar_core *c, const agar_song *s, uint32_t now, agar_cell out[LEARN_KEYS]) {
    agar_field all[AGAR_FIELDS];
    agar_memory m;
    agar_memory_read(c, &m);
    int n = agar_list_fields(s, &m, all);
    for (int k = 0; k < LEARN_KEYS; k++) { blank(&out[k]); out[k].label[0] = 0; }
    for (int i = 0; i < n; i++) {
        const agar_field *f = &all[i];
        bool last = s->learn.kind == LIST_TRAIN ? f->mode == LEARN_DAY && f->item + 1 == (s->learn.between ? s->learn.between : m.at.day) : f->mode == LEARN_PAGE ? f->item + 1 == s->learn.item : f->mode == LEARN_LIST && s->learn.item && f->item == LIST_PAGES + agar_learn_subject(&(agar_learn){.mode = LEARN_PAGE, .item = (uint8_t)(s->learn.item - 1)});
        for (int x = 0; x < f->wide; x++) {
            int far = f->mode == LEARN_PAGE || s->learn.kind ? 0 : agar_progress(&m, f->key / 16, f->key % 16 / 2) - x * 50, level = f->color % 8 + clamp((far + 12) * 4 / 50, 0, 4);
            put_cell(&out[f->key + x], last && now / 400 % 2 ? WHITE : AGAR_COLOR(f->color / 8, level), x < 2 ? f->label[x] : "", "");
        }
    }
}

static int row_of_lane(int lane, int lanes) { return lanes == 1 ? 2 : lanes < 4 ? lane * 2 + (lanes == 2) : lane; }

static void rhythm_view(agar_core *c, const agar_example *x, agar_cell out[LEARN_KEYS]) {
    static const uint8_t HUES[AGAR_LANES] = {9, 14, 2, 12, 5};
    for (int i = 0; i < x->lanes; i++) {
        const agar_lane *l = &x->lane[i];
        int column = atomic_load(&c->practice.column[i]);
        for (int k = 0; k < l->length; k++) {
            float beat = k * l->step / 4;
            char count[4] = "";
            if (fabsf(beat - roundf(beat)) < .01f) snprintf(count, sizeof count, "%d", (int)lroundf(beat) + 1);
            put_cell(&out[row_of_lane(i, x->lanes) * 16 + k], k == column ? WHITE : AGAR_COLOR(HUES[i], l->loud >> k & 1 ? 7 : l->hits >> k & 1 ? 5 : 1), count, "");
        }
    }
}

static void page_view(agar_core *c, const agar_song *s, uint32_t now, agar_cell out[LEARN_KEYS]) {
    static const char *const SHORT[4] = {"R", "3rd", "5th", "7th"};
    const agar_learn *l = &s->learn;
    agar_example x;
    for (int k = 0; k < LEARN_KEYS; k++) { blank(&out[k]); }
    if (!agar_page_example(s, l->item, l->example, &x)) return;
    if (x.kind == SHOWN_RHYTHM) {
        for (int k = 0; k < LEARN_KEYS; k++) out[k].label[0] = 0;
        rhythm_view(c, &x, out);
        return;
    }
    int now_at = l->now < x.count ? l->now : -1, group = now_at >= 0 ? x.event[now_at].group : 0;
    for (int k = 0; k < LEARN_KEYS; k++) {
        int pc = mod(agar_learn_note(s, k), 12);
        if (x.note[pc][0]) snprintf(out[k].label, sizeof out[k].label, "%s", x.note[pc]);
    }
    for (int i = 0; i < x.count; i++) {
        const agar_event *e = &x.event[i];
        if (e->group != group) continue;
        for (int n = 0; n < e->keys; n++) {
            int pc = mod(agar_learn_note(s, e->key[n]), 12);
            bool job = e->job[n] < JOB_NONE;
            put_cell(&out[e->key[n]], (uint8_t)(job ? agar_job_color(e->job[n]) : agar_interval_color(x.part[pc][0] ? x.part[pc] : "--")), x.note[pc], job ? SHORT[e->job[n]] : x.part[pc]);
        }
    }
    if (now_at < 0 || now - l->now_ms > FLASH_MS) return;
    for (int n = 0; n < x.event[now_at].keys; n++) out[x.event[now_at].key[n]].color = WHITE;
}

static void fade_view(const agar_song *s, const agar_lesson *t, uint32_t now, agar_cell out[LEARN_KEYS]) {
    const agar_learn *l = &s->learn;
    for (int k = 0; k < LEARN_KEYS; k++) {
        int pc = mod(agar_learn_note(s, k), 12);
        const agar_degree *d = agar_find_degree(t, pc);
        bool here = s->lights == LIGHTS_POSITION ? t->order[k] >= 0 : true;
        bool lit = !(l->dark >> pc & 1) && d && here;
        if (!lit) { blank(&out[k]); out[k].label[0] = 0; continue; }
        put_cell(&out[k], agar_interval_color(d->shortname), d->name, d->shortname);
    }
    if (l->turn == TURN_LISTEN && l->now >= 0 && now - l->now_ms < FLASH_MS) out[l->now].color = WHITE;
}

static void find_view(const agar_song *s, agar_cell out[LEARN_KEYS]) {
    const agar_learn *l = &s->learn;
    char name[5];
    agar_spell(l->from, name);
    for (int k = 0; k < LEARN_KEYS; k++) {
        out[k].label[0] = out[k].under[0] = 0;  // names would tell
        if (found(l, k)) out[k].color = WHITE;
    }
    if (l->from_key != NO_KEY) put_cell(&out[l->from_key], WHITE, name, "");
}

static void echo_view(const agar_song *s, const agar_lesson *t, uint32_t now, agar_cell out[LEARN_KEYS]) {
    const agar_learn *l = &s->learn;
    for (int k = 0; k < LEARN_KEYS; k++) { blank(&out[k]); out[k].label[0] = 0; }
    for (int i = 0; i < l->count && i < COUNT(l->phrase); i++) {
        if (!(l->known >> i & 1) || l->phrase[i] >= LEARN_KEYS) continue;
        int pc = mod(agar_learn_note(s, l->phrase[i]), 12);
        const agar_degree *d = agar_find_degree(t, pc);
        put_cell(&out[l->phrase[i]], agar_interval_color(d ? d->shortname : "--"), d ? d->name : AGAR_NOTE_NAMES[pc], d ? d->shortname : "");
    }
    if (l->now >= 0 && l->now < l->count && l->known >> l->now & 1 && now - l->now_ms < FLASH_MS) out[l->phrase[l->now]].color = WHITE;
}

static void follow_view(agar_core *c, const agar_song *s, const agar_lesson *t, uint32_t now, agar_cell out[LEARN_KEYS]) {
    static const char *const SHORT[4] = {"R", "3rd", "5th", "7th"};
    const agar_learn *l = &s->learn;
    agar_chord all[16];
    int n = chords_now(s, all), left = atomic_load(&c->practice.beats_left);
    for (int k = 0; k < LEARN_KEYS; k++) { blank(&out[k]); out[k].label[0] = 0; }
    if (!n) return;
    const agar_chord *h = &all[l->now < 0 ? 0 : l->now % n], *next = &all[(l->now + 1) % n];
    bool change = left == 1 && agar_pitch_class(next->root) != agar_pitch_class(h->root);
    for (int k = 0; k < LEARN_KEYS; k++) {
        int pc = mod(agar_learn_note(s, k), 12);
        bool here = s->lights == LIGHTS_POSITION ? t->order[k] >= 0 : true;
        char name[5];
        for (int i = 0; i < h->count; i++) {
            if (agar_pitch_class(h->note[i]) != pc || (s->lights == LIGHTS_ROOTS && h->job[i] != JOB_ROOT)) continue;
            if (!here && !(s->lights == LIGHTS_POSITION && k / 16 < 3)) continue;
            agar_spell(h->note[i], name);
            put_cell(&out[k], (uint8_t)agar_job_color(h->job[i]), name, SHORT[h->job[i]]);
            if (h->job[i] == JOB_ROOT && l->now >= 0 && now - l->now_ms < FLASH_MS) out[k].color = WHITE;  // the root shows itself first
        }
        if (change && agar_pitch_class(next->root) == pc) {  // and one beat ahead
            agar_spell(next->root, name);
            put_cell(&out[k], (uint8_t)(now / 170 % 2 ? agar_job_color(JOB_ROOT) : 0), name, "next");
        }
    }
    if (l->line != NO_KEY && l->line < LEARN_KEYS && now - l->line_ms < FLASH_MS) out[l->line].color = WHITE;
}

// Draws over the plain Keys page, which out holds already.
void agar_practice_view(agar_core *c, const agar_song *s, const agar_lesson *t, agar_cell out[AGAR_KEYS]) {
    const agar_learn *l = &s->learn;
    uint32_t now = atomic_load(&c->now_ms);
    bool down[128] = {false};
    if (!l->mode) return;
    put_cell(&out[112 + K_NEXT], AGAR_COLOR(HUE_KEYS, 4), "Next", "");
    if (l->mode > LEARN_LIST) put_cell(&out[112 + K_SHOW], AGAR_COLOR(HUE_KEYS, (l->turn == TURN_LISTEN && !agar_exercise(l->mode)) || (l->mode == LEARN_PAGE && l->now >= 0) ? 7 : 4), "Show me", "");
    switch (l->mode) {
        case LEARN_LIST: list_view(c, s, now, out); put_cell(&out[112 + K_SHOW], AGAR_COLOR(3, 5), l->kind ? "Map" : "Train", ""); return;
        case LEARN_HEAR: case LEARN_NAME: case LEARN_BUILD: case LEARN_GAME: case LEARN_SEEK: if (agar_ear_chooses(l)) { agar_ear_view(c, s, now, out); return; } agar_ear_view(c, s, now, out); break;
        case LEARN_PAGE: page_view(c, s, now, out); break;
        case LEARN_FADE: fade_view(s, t, now, out); break;
        case LEARN_FIND: find_view(s, out); if (l->race) agar_train_view(s, now, out); break;
        case LEARN_ECHO: echo_view(s, t, now, out); break;
        default: follow_view(c, s, t, now, out); break;
    }
    // Fingers are white, wherever that note is. Then right and wrong.
    for (int k = 0; k < LEARN_KEYS; k++) if (atomic_load(&c->down[k])) { int n = agar_learn_note(s, k); if (n >= 0 && n < 128) down[n] = true; }
    uint32_t since = now - l->wave_ms;
    for (int k = 0; k < LEARN_KEYS; k++) {
        int n = agar_learn_note(s, k);
        if (agar_no_note(l, k)) continue;  // the time, the levels
        if (n >= 0 && n < 128 && down[n]) out[k].color = WHITE;
        if (l->wave == NO_KEY || since > WAVE_MS) continue;
        float far = hypotf((float)(k % 16 - l->wave % 16), (float)(k / 16 - l->wave / 16)), ring = (float)since * 9 / WAVE_MS;
        if (fabsf(far - ring) < .8f) out[k].color = WHITE;
    }
    if (l->shake < LEARN_KEYS && now - l->shake_ms < SHAKE_MS) out[l->shake].color = (now - l->shake_ms) / 140 % 2 ? WHITE : 0;  // twice, like everything that flashes: no faster than three times a second
    if (l->blink < LEARN_KEYS) out[l->blink].color = now / 170 % 2 ? WHITE : 0;
}
