// How many presses from every page to every other one, found by trying keys on the real core.
//   gcc -std=gnu11 -O2 -w core/*.c tools/navigation.c -lm -o /tmp/navigation && /tmp/navigation
// A tap is one press, a hold is one press. Learn's pages count by chapter.
#include "../core/agar.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void emit(void *x, uint32_t f, int cable, const uint8_t b[3]) { (void)x; (void)f; (void)cable; (void)b; }
static agar_core *c, *kept[400];
static double beat;
static void run(double seconds) { for (int i = 0; i < seconds * 48000 / 256; i++) agar_render(c, 256, 48000, 120, beat, false, emit, 0); }
static void press(int k, bool hold) { agar_key(&c->from_link, k, true); run(hold ? .4 : .02); agar_key(&c->from_link, k, false); run(.02); }
static const char *const PAR[16] = {"Steps", "Pulses", "Division", "Cycles", "Repeats", "Time", "Voicing", "Range", "Velocity", "Sustain", "Random", "Timing", "Pitch", "Scale", "Channel", "When"};
static void name(char out[40]) {
    const agar_song *s = &c->song;
    const agar_learn *l = &s->learn;
    static const char *const VIEW[8] = {"The steps", "", "", "Length", "All tracks", "Keys", "Biblion", "Map"};
    if (s->view == AV_MIX) sprintf(out, "%s, all tracks", PAR[s->par]);
    else if (s->view == AV_PAGE) sprintf(out, "%s", PAR[s->par]);
    else if (s->view == AV_KEYS && l->mode == LEARN_LIST) sprintf(out, l->kind ? "%s, the list" : "The map", agar_subject(agar_learn_subject(l)));
    else if (s->view == AV_KEYS && l->mode == LEARN_PAGE) sprintf(out, "Learn: %s", agar_chapter_at(agar_page_chapter(l->item))->name);
    else if (s->view == AV_KEYS && l->mode) sprintf(out, "Game: %s", agar_game_name(l->mode));
    else sprintf(out, "%s", VIEW[s->view]);
}
static char names[400][40];
static int count;
static int find(void) {
    char n[40];
    name(n);
    for (int i = 0; i < count; i++) if (!strcmp(names[i], n)) return i;
    strcpy(names[count], n);
    kept[count] = malloc(sizeof *c);
    memcpy(kept[count], c, sizeof *c);
    return count++;
}
int main(int argc, char **argv) {
    static int way[400][400];
    c = malloc(sizeof *c);
    agar_init(c);
    run(.1);
    find();
    for (int i = 0; i < 400; i++) for (int j = 0; j < 400; j++) way[i][j] = i == j ? 0 : 99;
    for (int at = 0; at < count; at++) for (int k = 0; k < 128; k++) for (int hold = 0; hold < 2; hold++) {
        if (k >= 112 && k < 119) { if (k != 113 && k != 114) continue; }  // Play, Temp, Mute, Clear, Ctrl
        if (k == 121 || k == AGAR_HELP_KEY) continue;                                          // Undo
        memcpy(c, kept[at], sizeof *c);
        press(k, hold);
        if (c->song.latch || c->song.step >= 0) continue;
        way[at][find()] = way[at][find()] < 1 ? 0 : 1;
    }
    for (int m = 0; m < count; m++) for (int i = 0; i < count; i++) for (int j = 0; j < count; j++) if (way[i][m] + way[m][j] < way[i][j]) way[i][j] = way[i][m] + way[m][j];
    int many[10] = {0}, sum = 0, pairs = 0, most = 0;
    for (int i = 0; i < count; i++) for (int j = 0; j < count; j++) {
        if (i == j || !strcmp(names[j], "Map") || !strcmp(names[i], "Map")) continue;
        int w = way[i][j]; many[w > 9 ? 9 : w]++; sum += w; pairs++; if (w > most) most = w;
    }
    printf("%d pages, %d routes. Average %.2f presses, longest %d\n", count, pairs, (double)sum / pairs, most);
    for (int w = 1; w < 10; w++) if (many[w]) printf("  %d presses: %d routes (%d%%)\n", w, many[w], (many[w] * 100 + pairs / 2) / pairs);
    if (argc < 2) return 0;
    for (int i = 0; i < count; i++) { printf("%s", names[i]); for (int j = 0; j < count; j++) printf(",%d", way[i][j]); puts(""); }
}
