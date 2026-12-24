// What the open page is about, in one sentence and a few words. The window shows it in large letters, see panel in window.c.
//
// Also here: the known rhythms that Pulses, Steps and Rotate make. They come from "The Euclidean Algorithm Generates
// Traditional Musical Rhythms" by Godfried Toussaint (Bridges 2005). The descriptions are ours.
#include "agar.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int mod(int a, int n) { return ((a % n) + n) % n; }

// ---------------------------------------------------------------- the known rhythms

// A rhythm goes round in a circle. The same circle is another rhythm if it starts on another note, so each has a line of its own.
typedef struct { const char *steps, *text; } rhythm;
static const rhythm RHYTHMS[] = {
    {"x.x", "a Cuban conga rhythm"},
    {"x.x..", "a Persian rhythm from the 13th century"}, {"x..x.", "the five of many jazz and orchestra pieces"},
    {"x.xx", "cumbia from Colombia, and calypso from Trinidad"},
    {"x.x.x", "a Romanian folk dance"}, {"x.xx.", "another Persian rhythm from the 13th century"},
    {"x.x.x..", "the ruchenitza, a Bulgarian dance"}, {"x.x.x.x", "a Bulgarian dance in seven"},
    {"x..x..x.", "the Cuban tresillo, and the first half of the son clave"},
    {"x.x.x.x..", "the aksak of Turkey"},
    {"x..x..x..x.", "an eleven from modern rock"}, {"x..x..x..x..", "the hand clapping of a flamenco fandango"},
    {"xxxxx.", "the york samai, an Arab rhythm"},
    {"x.xx.xx", "the nawakhat, an Arab rhythm"},
    {"x.xx.xx.", "the Cuban cinquillo"}, {"xx.xx.x.", "the Spanish tango"},
    {"x.x.x.x.x", "the agsag samai, an Arab rhythm"}, {"x.x.x.xx.", "a Venda drum rhythm from South Africa"},
    {"x.x.x.x.x..", "an eleven from classical piano music"},
    {"x..x.x..x.x.", "the clapping of a Venda children's song from South Africa"},
    {"x..x..x...x..x..", "the bossa nova of Brazil"},
    {"x.xxxxxx", "a frame drum rhythm of the Tuareg in Libya"},
    {"x.xx.x.xx.x.", "a West African bell rhythm"},
    {"x.x..x.x.x..x.x.", "the samba of Brazil"}, {"x.x.x.x..x.x.x..", "a clapping rhythm from Ghana"},
    {"x.x.xx.x.x.x.xx.", "the cowbell of a Brazilian samba"}, {"x.x.x.xx.x.x.xx.", "a bell rhythm from the Central African Republic"},
    {"x.x.x.x.x.x..x.x.x.x.x..", "a rhythm of the Aka in Central Africa"}, {"x.x.x.x.xx.x.x.x.x.x.xx.", "a rhythm of the Aka in Central Africa"},
};
#define COUNT(a) (int)(sizeof(a) / sizeof *(a))

// Says what rhythm a track plays, if it is a known one, or how to turn it into one. False if it isn't.
bool agar_rhythm(const agar_track *t, char *out, size_t size) {
    int n = t->v[AP_STEPS], k = 0, best = -1, turn = 0;
    bool hit[AGAR_STEPS];
    out[0] = 0;
    for (int i = 0; i < n; i++) k += hit[i] = agar_hit(t, i);
    if (k < 2) return false;
    int part = n;  // the shortest piece it is made of
    for (int p = 1; p < n; p++) {
        if (n % p) continue;
        bool same = true;
        for (int i = p; i < n && same; i++) same = hit[i] == hit[i - p];
        if (same) { part = p; break; }
    }
    for (int length = n; best < 0; length = part) {
        for (int r = 0; r < COUNT(RHYTHMS); r++) {
            if ((int)strlen(RHYTHMS[r].steps) != length) continue;
            for (int by = 0; by < length; by++) {  // turned to the right by this much, it is that rhythm
                bool same = true;
                for (int i = 0; i < length && same; i++) same = hit[mod(i - by, length)] == (RHYTHMS[r].steps[i] == 'x');
                if (same && (best < 0 || by < turn)) { best = r; turn = by; }
            }
        }
        if (length == part) break;
    }
    if (best < 0) {
        int each = part > 0 && k == n / part ? part : 0;
        if (each > 1) snprintf(out, size, "An even beat: a note on every %d%s step.", each, each == 2 ? "nd" : each == 3 ? "rd" : "th");
        return each > 1;
    }
    if (!turn) snprintf(out, size, "This is %s.", RHYTHMS[best].text);
    else snprintf(out, size, "Rotate %d turns it into %s.", mod(t->v[AP_ROTATE] + turn, n), RHYTHMS[best].text);
    return true;
}

// ---------------------------------------------------------------- the pages

static const char *plural(int n) { return n == 1 ? "" : "s"; }

static void how_long(double sixteenths, char *out, size_t size) {
    double bars = sixteenths / 16, beats = sixteenths / 4;
    if (fabs(bars - round(bars)) < 1e-6 && bars > .5) snprintf(out, size, "%d bar%s", (int)round(bars), plural((int)round(bars)));
    else if (fabs(beats - round(beats)) < 1e-6 && beats > .5) snprintf(out, size, "%d beat%s", (int)round(beats), plural((int)round(beats)));
    else snprintf(out, size, "%.4g beats", beats);
}

void agar_about(const agar_song *s, char title[96], char text[260]) {
    const agar_track *t = &s->p.t[s->cur];
    const char *more = agar_param_about(s->par);
    char a[48], b[48];
    int first, second, n = t->v[AP_STEPS], own = 0;
    agar_key_params(s->par, &first, &second);
#define V(param) agar_get(t, param, s->step)
#define NAME(param, to) agar_format(param, V(param), to, sizeof to)
#define TITLE(...) snprintf(title, 96, __VA_ARGS__)
#define TEXT(...) snprintf(text, 260, __VA_ARGS__)
    title[0] = 0;
    TEXT("%s", more);
    how_long(n * AGAR_DIVISIONS[t->v[AP_DIVISION]], a, sizeof a);
    if (s->view == AV_LENGTH) {
        agar_format(AP_LENGTH, t->v[AP_LENGTH], b, sizeof b);
        if (isinf(AGAR_LENGTHS[t->v[AP_LENGTH]])) TITLE("It starts over after its %d step%s", n, plural(n)); else TITLE("It starts over after %s", b);
        TEXT("%d step%s of this track last %s. A shorter length cuts it off, and Endless plays all its steps.", n, plural(n), a);
        return;
    }
    if (s->view == AV_PATTERNS) {
        int play = 0;
        for (int i = 0; i < AGAR_TRACKS; i++) for (int k = 0; k < AGAR_STEPS; k++) if (k < s->p.t[i].v[AP_STEPS] && agar_hit(&s->p.t[i], k)) { play++; break; }
        TITLE("Pattern %d of bank %d", s->sheet % 16 + 1, s->sheet / 16 + 1);
        if (play == AGAR_TRACKS) TEXT("All its tracks play. All you do in a pattern stays in it."); else if (play) TEXT("%d of its %d tracks play. All you do in a pattern stays in it.", play, AGAR_TRACKS); else TEXT("It is empty. All you do in a pattern stays in it.");
        return;
    }
    if (s->view == AV_SOUND) {
        int sound = t->v[AP_SOUND];
        const agar_sound *q = &AGAR_SOUND[sound];
        TITLE("Track %d: %s", s->cur + 1, agar_sound_name(s->plays, sound));
        if (!s->plays) TEXT("This Petri only sends notes, so it can't play these. Petri with sounds can: in AUM, add it as an instrument.");
        else if (q->model >= 0) TEXT("%s Harmonics is its %s, Timbre its %s, Morph its %s.", q->about, q->words[0], q->words[1], q->words[2]);
        else TEXT("%s", !sound && s->plays == AGAR_PLAYS_ALL ? "The sound that goes with the track's MIDI channel. Tap another one above." : q->about);
        return;
    }
    if (s->view == AV_TEMPO) {
        if (s->count_in) TITLE("It counts %d bar%s before it records", s->count_in, plural(s->count_in)); else TITLE("It records right away");
        TEXT("The tempo comes from AUM. Hold Biblion to start or stop recording.");
        return;
    }
    if (s->view == AV_NOTE) {
        int many = __builtin_popcountll(s->note.has_it);
        if (many > 1) TITLE("Step %d, and %d more change with it", s->note.step + 1, many - 1); else TITLE("Step %d", s->note.step + 1);
        agar_lesson l;
        int pool[AGAR_POOL], count = agar_pool(t, s->note.step, pool), at = 0;
        char list[64] = "", name[8];
        agar_teach(s, &l);
        for (int i = 0; i < count; i++) if (s->note.pitch < 0 || pool[i] == s->note.pitch) { agar_spelled(&l, pool[i], name); at += snprintf(list + at, sizeof list - (size_t)at, "%s%s", at ? " " : "", name); }
        agar_format(AP_VELOCITY, agar_get(t, AP_VELOCITY, s->note.step), a, sizeof a);
        agar_format(AP_SUSTAIN, agar_get(t, AP_SUSTAIN, s->note.step), b, sizeof b);
        TEXT("%s%svelocity %s, %s of a step long. White is the note you held, pink ones change with it.", list, at ? ", " : "", a, b);
        if (!at) text[0] = 'V';
        return;
    }
    if (s->view == AV_MIX) {
        TITLE("%s on all %d tracks", AGAR_PARAMS[first].name, AGAR_TRACKS);
        TEXT("Each column is a track. Tap higher for more and lower for less. The number is in the lowest row.");
        return;
    }
    if (s->step >= 0 && s->view == AV_STEPS && AGAR_PARAMS[first].lock < 0 && first != AP_PITCH) {
        int many = __builtin_popcountll(s->more_steps | 1ull << s->step);
        if (many > 1) TITLE("%d steps picked", many); else TITLE("Step %d picked", s->step + 1);
        TEXT("Tap what to change in row 6, then a value. The dark ones belong to the whole track.");
        return;
    }
    for (int i = 0; i < n; i++) own += s->step < 0 && AGAR_PARAMS[first].lock >= 0 && t->locked[i] >> AGAR_PARAMS[first].lock & 1;
    switch (first) {
        case AP_STEPS: TITLE("%d step%s, %s long", n, plural(n), a); break;
        case AP_PULSES: {
            int k = 0;
            for (int i = 0; i < n; i++) k += agar_hit(t, i);
            TITLE("%d note%s over %d step%s", k, plural(k), n, plural(n));
            char known[140];
            if (agar_rhythm(t, known, sizeof known)) TEXT("%s", known);
            break;
        }
        case AP_DIVISION: NAME(AP_DIVISION, a); TITLE("Each step is %s long%s", a, t->v[AP_DIRECTION] == REVERSE ? ", running backwards" : t->v[AP_DIRECTION] == PING_PONG ? ", there and back" : ""); break;
        case AP_CYCLES: {
            int rounds = t->v[AP_CYCLES], has = 0;
            for (int i = 0; i < rounds; i++) has += t->cycle_has[i] != 0;
            if (rounds < 2) TITLE("Every round is the same");
            else if (has) TITLE("%d rounds, %d with settings of %s own", rounds, has, has == 1 ? "its" : "their");
            else TITLE("%d rounds, all the same so far", rounds);
            break;
        }
        case AP_REPEATS: {
            int r = V(AP_REPEATS), ramp = V(AP_RAMP);
            const char *how = ramp < 0 ? ", getting softer" : ramp > 0 ? ", getting louder" : "";
            if (!r) TITLE("Each note plays once"); else if (r >= AGAR_ENDLESS) TITLE("Each note repeats without end%s", how); else TITLE("Each note plays %d times%s", r + 1, how);
            break;
        }
        case AP_TIME: NAME(AP_TIME, a); TITLE("Repeats are %s apart%s", a, V(AP_PACE) < 0 ? ", getting faster" : V(AP_PACE) > 0 ? ", getting slower" : ""); if (!V(AP_REPEATS)) TEXT("You don't hear it yet, because Repeats is 0."); break;
        case AP_VOICING: {
            int v = V(AP_VOICING);
            const char *how = V(AP_STYLE) < 5 ? "as chords" : "one at a time";
            if (v) TITLE("%d note%s added %s, %s", abs(v), plural(abs(v)), v > 0 ? "above" : "below", how); else TITLE("The notes as they are, %s", how);
            break;
        }
        case AP_RANGE: {
            int v = V(AP_RANGE);
            agar_format(AP_PHRASE_LENGTH, t->v[AP_PHRASE_LENGTH], a, sizeof a);
            if (v) TITLE("Up to %d scale step%s %s, over %s", abs(v), plural(abs(v)), v > 0 ? "up" : "down", a); else TITLE("The notes stay where they are");
            break;
        }
        case AP_VELOCITY: case AP_SUSTAIN:
            NAME(first, a);
            if (first == AP_VELOCITY) snprintf(b, sizeof b, "Velocity %s", a); else snprintf(b, sizeof b, "Notes last %s of a step", a);
            if (own) TITLE("%s, %d step%s different", b, own, own == 1 ? " is" : "s are"); else TITLE("%s", b);
            break;
        case AP_RANDOM:
            if (!t->v[AP_RANDOM] && !t->v[AP_RANDOM_VELOCITY] && !t->v[AP_RANDOM_SUSTAIN]) TITLE("Nothing is random");
            else TITLE("Random notes %d, velocity %d, length %d", t->v[AP_RANDOM], t->v[AP_RANDOM_VELOCITY], t->v[AP_RANDOM_SUSTAIN]);
            break;
        case AP_TIMING: {
            int v = V(AP_TIMING), late = t->v[AP_DELAY];
            TITLE("%s%s", v > 0 ? "It swings" : v < 0 ? "Every second step comes early" : "Straight", late > 0 ? ", the whole track late" : late < 0 ? ", the whole track early" : "");
            break;
        }
        case AP_PITCH: {
            agar_lesson l;
            int pool[AGAR_POOL], many = agar_pool(t, s->step, pool), at = 0;
            char list[64] = "", name[8];
            agar_teach(s, &l);
            for (int i = 0; i < many; i++) { agar_spelled(&l, pool[i], name); at += snprintf(list + at, sizeof list - (size_t)at, "%s%s", i ? "  " : "", name); }
            if (many) TITLE("It plays %s", list); else TITLE("No notes yet");
            break;
        }
        case AP_SCALE: {
            agar_lesson l;
            agar_teach(s, &l);
            TITLE("%s", l.title);
            TEXT("%s.", l.about);
            break;
        }
        case AP_CHANNEL:
            if (t->input) snprintf(a, sizeof a, "channel %d", t->input); else snprintf(a, sizeof a, "any channel");
            TITLE("Plays channel %d, records from %s", t->v[AP_CHANNEL], a);
            break;
        case AP_ROUNDS: {
            int which, count;
            agar_which_round(V(AP_ROUNDS), &which, &count);
            const char *fill = V(AP_FILL) == FILL_ONLY ? ", only while Fill is on" : V(AP_FILL) == FILL_NOT ? ", only while Fill is off" : "";
            if (count < 2) TITLE("It plays every round%s", fill); else TITLE("It plays round %d of every %d%s", which, count, fill);
            break;
        }
        default: break;
    }
#undef V
#undef NAME
#undef TITLE
#undef TEXT
}
