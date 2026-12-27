// What stands in rooms, by itself, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
//   test pieces        one of each kind (said.h): what it is made of, its meshes, its lights and what may move, on one thread and on three
//   test spoilt <n>    n of them with some of their numbers and words changed: refused with a reason, or made
//   test stuffs        every stuff and coat there is a name for, new and old, and whole rooms
//   test race <n>      n threads at once
// run: pieces
// run: spoilt 600
// run: stuffs
// threads: race 4
#include <stdio.h>
#include <stdlib.h>
#include "room/paint.h"
#include "room/pieces.h"
#include "room/plan.h"
#include "room/room.h"

static const char *const SAID[] = {
#include "room/said.h"
};
enum { MANY = sizeof SAID / sizeof *SAID };
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static uint64_t more(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 0x100000001B3u; return h ^ h >> 29; }
static uint64_t sum_mesh(uint64_t h, const Mesh *m) {
    const char *wrong = mesh_wrong(m);
    if (wrong) give_up(wrong);
    for (size_t i = 0; i < m->at.n; i++) for (int k = 0; k < 3; k++) { float x = AT(m->at, i).c[k]; if (x != x) x = 0.f; h = more(h, &x, 4); }
    return more(more(h, m->from.p, m->from.n * 4), m->corners.p, m->corners.n * 4);
}
static Why none(void *of, Mem *m, const RShape *s, size_t most_, Mesh *out) { (void)of; (void)m; (void)s; (void)most_; (void)out; return "a room asks for no other shape"; }
static uint64_t piece(const char *said, unsigned threads, bool may_refuse, size_t *made) {
    Mem m; mem_open(&m);
    RGrown g = {0}; RoomWhole w = {0}; RoomLights lights = {0}; RoomParts mats = {0}; RShape cover; uint64_t h = 7;
    RRoomPiece p; Text t = {said, strlen(said)};
    if (!recipe_read(&m, recipe_way_RRoomPiece(), t, &p)) { if (!may_refuse) give_up("one of said.h cannot be read"); mem_close(&m); return 1; }
    Why why = room_split(&m, &p, &w);
    if (!why) why = room_lights(&m, &p, &lights);
    if (!why) why = room_mats(&m, &p, &mats);
    if (why) { h = more(h, why, strlen(why)); mem_close(&m); return h; }
    soft_covers(&m, &p, &cover);
    g.what.is = GROWN_KIND_ROOM; g.what.room = &p;
    WorldNeeds needs = {NULL, threads, NULL, none};
    for (size_t i = 0; i < w.parts.n; i++) {
        Mesh out = {0};
        g.part = w.parts.p[i].part; g.level = (uint8_t)(i % 3);
        why = room_grow(&m, &g, &needs, &out);
        if (why) h = more(h, why, strlen(why)); else { h = sum_mesh(h, &out); if (made) ++*made; }
        h = more(h, w.parts.p[i].mat, strlen(w.parts.p[i].mat));
    }
    h = more(more(h, &lights.n, sizeof lights.n), &mats.n, sizeof mats.n);
    mem_close(&m);
    return h;
}
static void pieces(void) {
    uint64_t h = 1; size_t made = 0;
    for (int i = 0; i < MANY; i++) {
        uint64_t a = piece(SAID[i], 1, false, &made), b = piece(SAID[i], 3, false, NULL);
        if (a != b) give_up("one thread and three do not make the same");
        h = more(h, &a, 8);
    }
    printf("%d pieces, %zu parts: %016llx\n", MANY, made, (unsigned long long)h);
}
static void spoilt(int n) {
    uint64_t h = 1; size_t made = 0; static char t[4096];
    for (int i = 0; i < n; i++) {
        uint32_t s = (uint32_t)i * 2654435761u + 5;
        const char *of = SAID[next(&s) % MANY]; size_t len_ = strlen(of);
        if (len_ >= sizeof t) continue;
        memcpy(t, of, len_ + 1);
        for (uint32_t k = 1 + next(&s) % 4; k; k--) for (int tries = 0; tries < 50; tries++) {
            size_t at = 1 + next(&s) % (len_ - 1);
            if (t[at] >= '1' && t[at] <= '9') { t[at] = t[at - 1] == ' ' && next(&s) % 4 == 0 ? '-' : (char)('0' + next(&s) % 10); break; }
            if (t[at] >= 'a' && t[at] <= 'z' && next(&s) % 40 == 0) { t[at] = 'q'; break; }
        }
        if (getenv("TELL")) fprintf(stderr, "%d %s\n", i, t);
        uint64_t a = piece(t, 1, true, &made);
        h = more(h, &a, 8);
    }
    printf("%d spoilt, %zu parts made: %016llx\n", n, made, (unsigned long long)h);
}
static void stuffs(void) {
    static const char *const NAMES[] = {"Wood", "Oak", "Panel", "Cloth", "Velvet", "Leather", "Brass", "Iron", "Steel", "Glass", "Marble", "Plaster", "Paper", "Carpet", "Rug", "Bed", "Linen", "Books", "Flame", "Glow", "Tile", "Gilt", "Mirror", "Wax", "Food", "Fur", "Screen", "Rubber", "Plastic", "Enamel", "Picture", "Blanket", "", "nothing at all"};
    static const char *const STYLES_[] = {"plain", "grand", "modern", "rustic", "", "odd"}, *const ROOMS[] = {"living", "bedroom", "kitchen", "study", "hall", "tavern", "", "none"};
    Mem m; mem_open(&m);
    size_t n = 0, items = 0;
    for (size_t i = 0; i < sizeof NAMES / sizeof *NAMES; i++) for (size_t k = 0; k < sizeof STYLES_ / sizeof *STYLES_; k++) for (uint32_t a = 0; a < 3; a++) {
        RoomLooks l = {.style = recipe_words(STYLES_[k]), .age = (double)a * 0.5, .seed = a * 77, .kind = recipe_words("")}; RStuff s; RLayers c = {0};
        n += room_stuff(&m, recipe_words(NAMES[i]), &l, &s);
        n += room_coats(&m, recipe_words(NAMES[i]), &l, &c);
        n += room_sheen(recipe_words(NAMES[i]), &s);
    }
    for (size_t i = 0; i < sizeof ROOMS / sizeof *ROOMS; i++) for (uint64_t s = 0; s < 6; s++) { RoomPlan p = {0}; room_whole(&m, recipe_words(ROOMS[i]), (D2){{3. + (double)s, 4.}}, s, &p); items += p.items.n; }
    mem_close(&m);
    printf("%zu stuffs, %zu things in rooms\n", n, items);
}
static void *run(void *of) { uint64_t *h = of; for (int i = 0; i < MANY; i++) { uint64_t a = piece(SAID[i], 2, false, NULL); *h = more(*h, &a, 8); } return NULL; }
static void race(int n) {
    pthread_t t[16]; uint64_t h[16];
    if (n > 16) n = 16;
    for (int i = 0; i < n; i++) { h[i] = 1; if (pthread_create(&t[i], NULL, run, &h[i])) give_up("no thread"); }
    for (int i = 0; i < n; i++) pthread_join(t[i], NULL);
    for (int i = 1; i < n; i++) if (h[i] != h[0]) give_up("two threads did not make the same");
    printf("%d threads alike: %016llx\n", n, (unsigned long long)h[0]);
}
int main(int argc, char **argv) {
    const char *what = argc > 1 ? argv[1] : "pieces"; int n = argc > 2 ? atoi(argv[2]) : 100;
    if (!strcmp(what, "pieces")) pieces(); else if (!strcmp(what, "spoilt")) spoilt(n); else if (!strcmp(what, "stuffs")) stuffs(); else race(n);
    return 0;
}
