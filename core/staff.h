// Part of core/window.c: the notes of an exercise as they are written, agar_learn.note, or its rhythm.
// 1 is the distance between two lines of the staff.
#include "glyphs.h"
#include "practice.h"

static void glyph(pen *d, int which, double x, double y, double space, uint32_t color) {
    agar_ink *q = ink(d, INK_SHAPE, 0, 0, 0, 0, color);
    for (int i = 0; i < GLYPH[which].count; i++) { const short *p = GLYPH_POINT[GLYPH[which].first + i]; corner(d, q, x + p[0] * space / 100, y + p[1] * space / 100); }
}
static double glyph_wide(int which, double space) { return GLYPH[which].wide * space / 100.; }

// How far above the middle line, in steps of half a space.
static int height_of(int clef, int octave, int letter) { static const int MIDDLE[4] = {34, 22, 28, 26}; return octave * 7 + letter - MIDDLE[clef & 3]; }

static double write_clef(pen *d, const agar_learn *l, double x, double mid, double space, uint32_t color) {  // and the key. Where the notes begin
    static const int CLEF[4] = {G_G_CLEF, G_F_CLEF, G_C_CLEF, G_C_CLEF};
    static const double LINE[4] = {1, -1, 0, -1};
    glyph(d, CLEF[l->clef & 3], x + space * .4, mid + LINE[l->clef & 3] * space, space, color);
    x += space * 3.9;
    static const int8_t SHARPS[2][7] = {{4, 1, 5, 2, -1, 3, 0}, {-2, 2, -1, 3, 0, 4, 1}}, FLATS[7] = {0, 3, -1, 2, -2, 1, -3}, SHIFT[4] = {0, -2, -1, 1};
    int signs = l->signature, clef = l->clef & 3;
    for (int i = 0; i < abs(signs) && i < 7; i++) {
        int up = signs < 0 ? FLATS[i] + SHIFT[clef] : clef == CLEF_TENOR ? SHARPS[1][i] : SHARPS[0][i] + SHIFT[clef];
        glyph(d, signs > 0 ? G_ACCIDENTAL_SHARP : G_ACCIDENTAL_FLAT, x, mid - up * space / 2, space, color);
        x += space * (signs > 0 ? 1.05 : .95);
    }
    return x + space * (signs ? .8 : .2);
}

static void write_note(pen *d, const agar_learn *l, const agar_written *n, double x, double sign_x, double mid, double space, uint32_t color, uint32_t line_color) {
    int up = height_of(l->clef, n->octave, n->name.letter);
    double y = mid - up * space / 2, wide = glyph_wide(G_NOTEHEAD_WHOLE, space);
    for (int k = 6; k <= abs(up); k += 2) line(d, x - space * .4, mid - (up > 0 ? k : -k) * space / 2, x + wide + space * .4, mid - (up > 0 ? k : -k) * space / 2, space * .13, line_color);
    glyph(d, G_NOTEHEAD_WHOLE, x, y, space, color);
    int usual = 0;  // what the key does to this letter anyway
    for (int i = 0; i < abs(l->signature); i++) if (mod(l->signature > 0 ? 3 + 4 * i : 6 + 3 * i, 7) == n->name.letter) usual = l->signature > 0 ? 1 : -1;
    int shift = n->name.shift;
    if (shift == usual) return;
    int which = shift > 0 ? G_ACCIDENTAL_SHARP : shift < 0 ? G_ACCIDENTAL_FLAT : G_ACCIDENTAL_NATURAL;
    double sign_wide = glyph_wide(which, space), at = sign_x - sign_wide - space * .25;
    for (int i = 0; i < (abs(shift) > 1 ? 2 : 1); i++) glyph(d, which, at - i * sign_wide * .95, y, space, color);
}

// Durations are counted in 16ths, with triplets in thirds of a beat. A note that goes over a beat becomes two that are tied.
typedef struct { int at, length; bool tied; } written_hit;
static int write_out(uint16_t row, int steps, written_hit out[40]) {
    int each = steps == 8 ? 2 : 1, beat = steps == 12 ? 3 : 4, all = steps * each, n = 0;
    for (int i = 0; i < steps; i++) {
        if (!(row >> i & 1)) continue;
        int next = i + 1, at = i * each;
        while (next < steps && !(row >> next & 1)) next++;
        for (int left = (next - i) * each; left > 0 && n < 40;) {
            int room = beat - at % beat, take = left < room ? left : room;
            if (!(at % beat) && left >= beat) {
                int beats = left / beat;
                take = beats >= 4 && !at ? 4 * beat : beats >= 3 && at / beat < 2 && all >= at + 3 * beat ? 3 * beat : beats >= 2 && (at / beat) % 2 == 0 ? 2 * beat : beat;
                if (beat == 4 && left == 6) take = 6;
            }
            out[n++] = (written_hit){at, take, left > take};
            at += take;
            left -= take;
        }
    }
    return n;
}

static void write_rhythm(pen *d, const agar_learn *l, uint16_t row, double x, double y, double w, double h) {
    uint32_t color = THEME(T_INK);
    int steps = l->row_steps ? l->row_steps : 16, all = steps == 8 ? 16 : steps, beat = steps == 12 ? 3 : 4, n;
    double space = limit(fmin(h / 8.2, w / (all * 1.9 + 5)), 4, 15), mid = y + h * .5 + space * 1.7, left = x + space * 4.6, each = (w - space * 6) / all, stem = space * 3.4;
    written_hit hit[40];
    line(d, x, mid, x + w - 4, mid, space * .13, THEME(T_SOFT));
    static const int TOP[3] = {G_TIME_SIG4, G_TIME_SIG5, G_TIME_SIG7};
    int meter = steps == 10 ? 1 : steps == 14 ? 2 : 0;
    glyph(d, TOP[meter], x + space * .8, mid - space, space, color);
    glyph(d, meter ? G_TIME_SIG8 : G_TIME_SIG4, x + space * .8, mid + space, space, color);
    n = write_out(row, steps, hit);
    double head = glyph_wide(G_NOTEHEAD_BLACK, space);
#define AT(i) (left + hit[i].at * each)
    for (int i = 0; i < n; i++) {
        int long_ = hit[i].length, of = long_ * 4 / beat;  // in quarters of a beat
        bool dotted = beat == 4 ? long_ == 3 || long_ == 6 || long_ == 12 : long_ == 9;
        int whole = long_ >= 4 * beat, half = long_ >= 2 * beat && !whole;
        double px = AT(i);
        glyph(d, whole ? G_NOTEHEAD_WHOLE : half ? G_NOTEHEAD_HALF : G_NOTEHEAD_BLACK, px, mid, space, color);
        if (dotted) dot(d, px + head + space * .45, mid - space * .45, space * .2, color);
        if (!whole) line(d, px + head - space * .07, mid - space * .15, px + head - space * .07, mid - stem, space * .13, color);
        if (hit[i].tied && i + 1 < n) {
            double to = AT(i + 1), from = px + head * .8, deep = space * .55, base = mid + space * .75;
            agar_ink *q = edge(ink(d, INK_SHAPE, 0, 0, 0, 0, color), 0, 0);
            for (int k = 0; k <= 10; k++) corner(d, q, from + (to + head * .2 - from) * k / 10, base + deep * sin(M_PI * k / 10));
            for (int k = 10; k >= 0; k--) corner(d, q, from + (to + head * .2 - from) * k / 10, base + (deep + space * .16) * sin(M_PI * k / 10));
        }
        (void)of;
    }
    for (int b = 0; b * beat < all; b++) {  // the notes of a beat that are shorter than it hang together
        int first = -1, last = -1, shorter = 0;
        for (int i = 0; i < n; i++) if (hit[i].at / beat == b && hit[i].length < beat) { if (first < 0) first = i; last = i; shorter++; }
        if (first < 0) continue;
#define FLAGS(i) (beat == 4 ? hit[i].length == 1 ? 2 : 1 : hit[i].length == 1 ? 1 : 0)
        double top = mid - stem, thick = space * .5;
        if (first == last) { if (FLAGS(first)) glyph(d, FLAGS(first) > 1 ? G_FLAG16TH_UP : G_FLAG8TH_UP, AT(first) + head - space * .1, top, space, color); }
        else for (int level = 1; level < 3; level++) for (int i = first; i <= last; i++) {
            if (FLAGS(i) < level) continue;
            bool joins = i < last && FLAGS(i + 1) >= level, joined = i > first && FLAGS(i - 1) >= level;
            double from = AT(i) + head - space * .13, to = joins ? AT(i + 1) + head : 0, ty = top + (level - 1) * space * .75;
            if (joins) box(d, from, ty, to - from, thick, 0, color);
            else if (!joined) { double stub = space * .9; bool back = i > first; box(d, back ? from - stub + space * .13 : from, ty, stub, thick, 0, color); }
        }
        if (beat == 3) text(d, (AT(first) + AT(last)) / 2, top - space * 1.9, head * 1.6, space * 1.7, "3", FONT_BOLD, space * 1.7, color);
    }
#undef FLAGS
#undef AT
}

static void staff(pen *d, const agar_learn *l, double x, double y, double w, double h) {
    const agar_level *q = &agar_see_levels(l->mode, l->kind)[(int)limit(l->level, 1, agar_levels(l->mode, l->kind)) - 1];
    bool hides = l->gone, rhythm = l->kind == ABOUT_RHYTHM, chords = l->kind == ABOUT_CHORDS || l->kind == ABOUT_PROGRESSIONS;
    uint32_t black = THEME(T_INK), soft = THEME(T_SOFT), right = THEME(T_LEAF);
    edge(box(d, x, y, w, h, 9, 0xFFFFFF22), 1.5, THEME(T_BORDER));
    if (rhythm) {
        if (hides || (q->how & SEE_EAR && l->turn != TURN_RIGHT && !l->told)) text(d, x, y, w, h, "?", FONT_BOLD, h * .5, soft);
        else write_rhythm(d, l, l->row[agar_see_builds(l) ? 0 : l->answer[0] & 3], x + 10, y, w - 20, h);
        return;
    }
    int columns = 0, before = -1;
    for (int i = 0; i < l->written; i++) { if (!chords || l->note[i].part != before) columns++; before = l->note[i].part; }
    double units = 5 + abs(l->signature) * 1.05 + columns * (columns > 9 ? 3.2 : 4.2), space = limit(fmin(h / 11.5, (w - 24) / units), 4, 17), mid = y + h / 2;
    double all = fmin(w - 24, fmax(units * space * 1.25, w * .5)), left = x + (w - all) / 2;
    for (int i = -2; i <= 2; i++) line(d, left, mid + i * space, left + all, mid + i * space, space * .11, soft);
    if (hides) { text(d, left, mid - space * 2, all, space * 4, "?", FONT_BOLD, space * 3.6, black); return; }
    double from = write_clef(d, l, left, mid, space, black), step = (left + all - from) / fmax(columns, 1), wide = glyph_wide(G_NOTEHEAD_WHOLE, space);
    if (l->kind == ABOUT_KEYS && l->mode == LEARN_NAME && l->turn != TURN_RIGHT) return;  // the signs tell it
    int column = -1, part = l->done < l->count ? l->done : l->count - 1;
    before = -1;
    for (int i = 0; i < l->written; i++) {
        const agar_written *n = &l->note[i];
        if (!chords || n->part != before) column++;
        bool first = n->part != before;
        before = n->part;
        double at = from + (column + .5) * step - wide / 2, sign = at;
        if (!agar_see_shows(l, i)) continue;
        if (chords) {  // notes that are neighbors stand side by side, and so do their signs
            int up = height_of(l->clef, n->octave, n->name.letter), side = 0, stands = 0;
            for (int k = i; k > 0 && !first && l->note[k - 1].part == n->part; k--) if (height_of(l->clef, l->note[k].octave, l->note[k].name.letter) - height_of(l->clef, l->note[k - 1].octave, l->note[k - 1].name.letter) == 1) side ^= 1; else break;
            for (int k = i - 1; k >= 0 && l->note[k].part == n->part; k--) if (up - height_of(l->clef, l->note[k].octave, l->note[k].name.letter) < 6) stands++;
            at += side * wide * .92;
            sign -= stands % 3 * space * 1.15;
        }
        bool asked = agar_see_builds(l) ? n->part == GIVEN || l->kind != ABOUT_NOTES || l->have >> n->part & 1 : l->kind == ABOUT_INTERVALS ? i == part || i == part + 1 : l->kind == ABOUT_NOTES || l->kind == ABOUT_PROGRESSIONS ? n->part == part : true;
        uint32_t color = l->turn == TURN_RIGHT ? right : agar_see_builds(l) && l->kind == ABOUT_NOTES ? asked ? right : black : asked ? black : soft;
        write_note(d, l, n, at, sign, mid, space, color, soft);
    }
}

// A page about notes: its words, the example on the staff, and all six rows of keys.
static agar_name spelled(const char *name) {
    agar_name n = {(int8_t)(strchr("CDEFGAB", name[0]) - "CDEFGAB"), 0};
    for (name++; *name; name++) n.shift += *name == '#' ? 1 : -1;
    return n;
}
static void note_page(pen *d, double room) {
    agar_window *w = d->w;
    const agar_learn *open = &w->song.learn;
    char title[48], text_[400], part[48], about[400], line_[64];
    agar_example x;
    double big = limit(room * .07, 19, 38), size = limit(room * .036, 14, 22), y = 0;
    agar_page_words(&w->song, open->item, -1, title, text_);
    agar_page_words(&w->song, open->item, open->example, part, about);
    int of = agar_page_examples(&w->song, open->item), lines;
    if (room > 250) {  // a small window has only room for the example
        words(d, 2, y, w->width - 4, big * 1.15, title, FONT_BOLD, big, THEME(T_INK));
        y += big * 1.2;
        lines = lines_of(text_, size, w->width - 4);
        words(d, 2, y, w->width - 4, size * 1.2 * lines, text_, FONT_HAND, size, THEME(T_INK))->lines = lines == 1;
        y += size * 1.2 * lines + size * .5;
    }
    snprintf(line_, sizeof line_, "%d of %d: %s", open->example + 1, of, part);
    words(d, 2, y, w->width - 4, size * 1.25, line_, FONT_BOLD, size, THEME(T_TITLE));
    y += size * 1.25;
    lines = lines_of(about, size, w->width - 4);
    words(d, 2, y, w->width - 4, size * 1.2 * lines, about, FONT_HAND, size, THEME(T_INK))->lines = lines == 1;
    y += size * 1.2 * lines + size * .4;
    if (!agar_page_example(&w->song, open->item, open->example, &x)) return;
    double space = room - y, high = limit(space * .42, 44, 230), each = fmin((space - high + GAP) / 6, 60);
    agar_learn l = *open;  // as a question that is asked now
    l.mode = LEARN_NAME; l.level = 1; l.done = 0; l.count = 1; l.turn = TURN_YOURS; l.gone = l.told = false; l.signature = 0; l.written = 0;
    if (x.kind == SHOWN_RHYTHM) {
        l.kind = ABOUT_RHYTHM; l.row_steps = 16; l.row[0] = x.lane[0].hits; l.answer[0] = 0;
        if (x.lane[0].length == 8) l.row[0] |= (uint16_t)(l.row[0] << 8);
    } else {
        int low = 1000, first = agar_page_chapter(open->item);
        bool bass = open->item == agar_chapter_at(first)->first + 4;
        l.kind = ABOUT_NOTES;
        l.clef = bass ? CLEF_F : CLEF_G;
        for (int i = 0; i < x.count; i++) { int p = agar_learn_note(&w->song, x.event[i].key[0]); low = p < low ? p : low; }
        int from = bass ? open->example == 2 ? 55 : 43 : 60, up = from + mod(low - from, 12) - low;
        for (int i = 0; i < x.count && l.written < AGAR_WRITTEN; i++) {
            int p = agar_learn_note(&w->song, x.event[i].key[0]) + up;
            static const int BASE[7] = {0, 2, 4, 5, 7, 9, 11};
            const char *name = x.event[i].name[0] ? x.event[i].name : x.note[mod(p, 12)];
            agar_name n = spelled(name);
            l.note[l.written++] = (agar_written){n, (int8_t)((p - n.shift - BASE[n.letter]) / 12 - 1), (uint8_t)(open->now < 0 || open->now == i ? 0 : 1)};
        }
    }
    staff(d, &l, 0, y, w->width, high - 8);
    keys(d, 0, 6, y + high, each * 6 - GAP, 0);
}
