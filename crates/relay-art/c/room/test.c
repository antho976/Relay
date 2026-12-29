// What stands in rooms, by itself, with no Rust round it, for the tools that find memory errors and threads that clash (check.sh).
//   test pieces        one of each kind (said.h): what it is made of, its meshes, its lights and what may move, on one thread and on three
//   test spoilt <n>    n of them with some of their numbers and words changed: refused with a reason, or made
//   test stuffs        every stuff and coat there is a name for, new and old, and whole rooms
//   test joined        every kind of furniture as large as it usually is: nothing of it hangs in the air, what lies on a lid goes with it, a shelf's
//                      books are of many colours, and what is painted on them does not cover all where a picture is too coarse to show it
//   test race <n>      n threads at once
// run: pieces
// run: joined
// run: spoilt 600
// run: stuffs
// threads: race 4
#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include "room/paint.h"
#include "room/pieces.h"
#include "room/plan.h"
#include "room/room.h"

static const char *const SAID[] = {
#include "room/said.h"
// Made here first.
"Piece { what: \"kitchen\", kind: \"run\", style: \"worn\", size: [0.7, 0.68, 1.9], n: 0, open: 0.9, fill: 0.9, age: 0.9, seed: 3, with: [\"fridge\"], only: All, detail: 0 }",
"Piece { what: \"kitchen\", kind: \"run\", style: \"scifi\", size: [0.7, 0.68, 1.9], n: 0, open: 0.0, fill: 0.5, age: 0.1, seed: 8, with: [\"fridge\"], only: Mover(0), detail: 0 }",
"Piece { what: \"things\", kind: \"web\", style: \"worn\", size: [1.2, 0.02, 1.5], n: 0, open: 0.0, fill: 0.8, age: 0.8, seed: 2, with: [], only: All, detail: 0 }",
"Piece { what: \"things\", kind: \"cobweb\", style: \"worn\", size: [0.7, 0.7, 0.7], n: 0, open: 0.0, fill: 0.6, age: 0.6, seed: 5, with: [], only: All, detail: 0 }",
"Piece { what: \"wall\", kind: \"solid\", style: \"worn\", size: [3.0, 0.2, 2.8], n: 0, open: 0.0, fill: 0.6, age: 0.9, seed: 4, with: [\"papered\"], only: All, detail: 0 }",
"Piece { what: \"wall\", kind: \"solid\", style: \"modern\", size: [2.0, 0.2, 2.6], n: 0, open: 0.0, fill: 0.6, age: 0.1, seed: 4, with: [\"papered\"], only: All, detail: 0 }",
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
// ---- as it would be joined
// What a build says of a shape, as built/built.h has it: other names of that file are also names of room/pieces.h.
typedef struct { const char *check, *message, *fix; size_t face; } BuiltLook;
LIST(BuiltLook, BuiltLooks);
BuiltLooks built_looks(Mem *m, const Mesh *of);
typedef struct { const char *what, *kinds; D3 (*usual)(Text what, Text kind, Text style); } Sort;
static D3 seat_of(Text what, Text kind, Text style) { return seat_usual(IS(what, "sofa") ? what : kind, style); }
static D3 lamp_of(Text what, Text kind, Text style) { (void)what; return lit_usual(kind, style); }
static D3 thing_of(Text what, Text kind, Text style) { (void)what; (void)style; return trinket_usual(kind); }
static const Sort SORTS[] = {{"chair", "chair armchair stool bench office", seat_of}, {"sofa", "sofa", seat_of}, {"table", "dining round side coffee counter", desk_usual}, {"desk", "writing work", desk_usual},
    {"shelf", "bookcase wall rack", store_usual}, {"cupboard", "wardrobe cabinet drawers locker chest", store_usual}, {"bed", "double single bunk pallet", soft_usual},
    {"lamp", "table floor ceiling wall candle lantern", lamp_of}, {"things", "banner curtain supper papers glassware bottles barrel bucket plant picture chains tank monitor", thing_of}};
static const char *const STYLES[] = {"medieval", "modern", "worn", "scifi"};
static RRoomPiece usual_piece(const Sort *s, Text kind, const char *style, uint64_t seed) {
    Text what = recipe_words(s->what), st = recipe_words(style); double age = IS(st, "medieval") ? 0.35 : IS(st, "modern") ? 0.05 : IS(st, "worn") ? 0.75 : 0.15;
    if (IS(what, "chair")) what = recipe_words("seat");
    if (IS(what, "sofa")) { what = recipe_words("seat"); kind = recipe_words("sofa"); }
    return (RRoomPiece){.what = what, .kind = kind, .style = st, .size = s->usual(recipe_words(s->what), kind, st), .fill = 0.6, .age = age, .seed = seed, .only = {.is = SHOP_ONLY_ALL}};
}
/// Where one of those is, and what it is of.
typedef struct { const char *mat; D3 lo, hi; } Lies;
LIST(Lies, Lying);
/// All of a piece as one mesh, each thing of it that hangs together a part of its own.
static uint32_t top_of(Ids *of, uint32_t x) { while (AT(*of, x) != x) { of->p[x] = AT(*of, of->p[x]); x = of->p[x]; } return x; }
static Mesh all_of(Mem *m, RRoomPiece *p, const RoomWhole *w, Lying *lie) {
    V3s at = {0}; Tris tris = {0}; Ids of = {0}, part = {0}, name = {0}, by = {0}; WorldKept kept; RGrown g = {.what = {.is = GROWN_KIND_ROOM, .room = p}}; WorldNeeds needs = {NULL, 2, &kept, none};
    wild_keep(&kept);
    for (size_t i = 0; i < w->parts.n; i++) {
        Mesh one; g.part = w->parts.p[i].part;
        if (room_grow(m, &g, &needs, &one)) give_up("a usual piece is refused");
        uint32_t first = (uint32_t)at.n;
        for (size_t k = 0; k < one.at.n; k++) { PUSH(m, at, one.at.p[k]); PUSH(m, of, (uint32_t)of.n); PUSH(m, by, (uint32_t)i); }
        for (size_t f = 0; f + 1 < one.from.n; f++) { const uint32_t *v = &AT(one.corners, one.from.p[f]); for (int k = 1; k < 3; k++) of.p[top_of(&of, first + v[k])] = top_of(&of, first + v[0]); PUSH(m, tris, (Tri){{first + v[0], first + v[1], first + v[2]}}); }
    }
    wild_forget(&kept);
    if (IS(p->kind, "chains")) {                                                // they hang on a wall: there is one
        uint32_t first = (uint32_t)at.n; float y = -FLT_MAX, x = (float)p->size.c[0], z = (float)p->size.c[2] * 2.f;
        for (size_t i = 0; i < first; i++) y = mostf(y, AT(at, i).c[1]);
        PUSH(m, at, v3(-x, y, 0.f)); PUSH(m, at, v3(x, y, 0.f)); PUSH(m, at, v3(x, y, z)); PUSH(m, at, v3(-x, y, z));
        for (uint32_t k = 0; k < 4; k++) { PUSH(m, of, first); PUSH(m, by, 0u); }
        PUSH(m, tris, (Tri){{first, first + 1, first + 2}}); PUSH(m, tris, (Tri){{first, first + 2, first + 3}});
    }
    uint32_t many = 0;
    for (size_t i = 0; i < of.n; i++) { bool own = top_of(&of, (uint32_t)i) == i; PUSH(m, name, own ? many : 0u); many += own; if (own) PUSH(m, *lie, ((Lies){w->parts.p[AT(by, i)].mat, wide(AT(at, i)), wide(AT(at, i))})); }
    for (size_t t = 0; t < tris.n; t++) PUSH(m, part, AT(name, top_of(&of, tris.p[t].v[0])));
    for (size_t i = 0; i < of.n; i++) { Lies *l = &AT(*lie, AT(name, top_of(&of, (uint32_t)i))); for (int k = 0; k < 3; k++) { l->lo.c[k] = least(l->lo.c[k], (double)AT(at, i).c[k]); l->hi.c[k] = most(l->hi.c[k], (double)AT(at, i).c[k]); } }
    Mesh out = mesh_of_tris(m, at, tris); Data d = {.kind = OF_U32, .u32 = part};
    mesh_set(m, &out, "part", BY_FACE, &d);
    return out;
}
/// What of a field is left in the open, where a picture is too coarse for every pattern in it: each is its own middle, and nothing is near.
static double coarse(const RField *f) {
    double a = 0.;
    switch (f->is) {
    case FIELD_NUM: return f->num;
    case FIELD_NOISE: return 0.5;
    case FIELD_STEP: a = within((coarse(f->step.of) - f->step.a) / (f->step.b - f->step.a), 0., 1.); return a * a * (3. - 2. * a);
    case FIELD_POW: return pow(most(coarse(f->pow.of), 0.), f->pow.by);
    case FIELD_CURVE: {
        D2s p = f->curve.points; double x = coarse(f->curve.of);
        if (x <= p.p[0].c[0]) return p.p[0].c[1];
        for (size_t i = 1; i < p.n; i++) if (x <= p.p[i].c[0]) return p.p[i - 1].c[1] + (p.p[i].c[1] - p.p[i - 1].c[1]) * (x - p.p[i - 1].c[0]) / most(p.p[i].c[0] - p.p[i - 1].c[0], 1e-9);
        return p.p[p.n - 1].c[1];
    }
    case FIELD_OP:
        for (size_t i = 0; i < f->op.of.n; i++) {
            double b = coarse(&f->op.of.p[i]);
            if (!i) a = b; else if (f->op.how == FIELD_HOW_ADD) a += b; else if (f->op.how == FIELD_HOW_SUB) a -= b; else if (f->op.how == FIELD_HOW_MUL) a *= b; else if (f->op.how == FIELD_HOW_MAX) a = most(a, b); else if (f->op.how == FIELD_HOW_MIN) a = least(a, b); else give_up("a new way to join fields: say it here");
        }
        return a;
    default: return 0.;
    }
}
/// The rest of what is told in `joined`.
static void laid(void) {
    Mem m; mem_open(&m);
    // A settle's cushion lies on its lid.
    RRoomPiece p = usual_piece(&SORTS[1], recipe_words("sofa"), "medieval", 1); RoomWhole w;
    if (room_split(&m, &p, &w)) give_up("a settle is refused");
    for (size_t i = 0; i < w.parts.n; i++) if (!strcmp(w.parts.p[i].mat, "Cloth") && w.parts.p[i].mover < 0) give_up("a settle's cushion stays in the air when its lid is lifted");
    // Every book of a full case can have a colour of its own: no part holds a whole shelf of them.
    p = usual_piece(&SORTS[4], recipe_words("bookcase"), "modern", 1);
    p.fill = 1.; p.size.c[0] = 3.6;
    if (room_split(&m, &p, &w)) give_up("a bookcase is refused");
    size_t parts = 0, all = 0, largest = 0; RGrown g = {.what = {.is = GROWN_KIND_ROOM, .room = &p}}; WorldNeeds needs = {NULL, 2, NULL, none};
    for (size_t i = 0; i < w.parts.n; i++) if (!strcmp(w.parts.p[i].mat, "Books")) {
        Mesh one; Mem own; mem_open(&own); g.part = w.parts.p[i].part;      // with nothing kept each part builds all of the case
        if (room_grow(&own, &g, &needs, &one)) give_up("a bookcase is refused");
        parts++; all += one.from.n - 1; largest = upper_n(largest, one.from.n - 1); mem_close(&own);
    }
    if (parts < 20 || largest * parts > all * 4) { fprintf(stderr, "%zu parts of books, %zu faces, the largest %zu\n", parts, all, largest); give_up("one part of a bookcase has most of its books"); }
    // What is drawn on paint must not cover all of it from afar.
    const RoomLooks l = {.style = recipe_words("worn"), .age = 0.75, .half = {{0.5, 0.5}}, .kind = recipe_words("wardrobe")}; RLayers coats = {0};
    if (!room_coats(&m, recipe_words("Painted"), &l, &coats)) give_up("there is no paint");
    for (size_t i = 1; i < coats.n; i++) if (coats.p[i].mask) { double c = coarse(coats.p[i].mask); if (c > 0.5) { fprintf(stderr, "coat %zu of the paint covers %.2f of it from afar\n", i, c); give_up("a coat of cracks or chips covers all that is painted"); } }
    printf("a cushion on its lid, %zu parts of books, the largest %zu of %zu faces, %zu coats of paint\n", parts, largest, all, coats.n);
    mem_close(&m);
}
/// What an abandoned house has: every fridge has an inside, and nothing of it, of a web or of old paper goes on where there is nothing to hold it.
static void haunted(void) {
    size_t many = 0, wrong = 0;
    for (uint64_t seed = 1; seed < 7; seed++) for (size_t s = 0; s < COUNT(STYLES); s++) for (int k = 0; k < 4; k++) {
        static const char *const KINDS[] = {"run", "solid", "web", "cobweb"}; static const D3 SIZES[] = {{{0.7, 0.68, 1.9}}, {{3., 0.2, 2.8}}, {{1.4, 0.02, 0.9}}, {{0.8, 0.6, 0.7}}};
        if (k == 0 && s == 0) continue;                                         // a medieval larder is no fridge
        Mem m; mem_open(&m); RoomWhole w; RTexts with = {0};
        if (k < 2) PUSH(&m, with, recipe_words(k ? "papered" : "fridge"));
        RRoomPiece p = {.what = recipe_words(k == 0 ? "kitchen" : k == 1 ? "wall" : "things"), .kind = recipe_words(KINDS[k]), .style = recipe_words(STYLES[s]), .size = SIZES[k], .open = (double)(seed % 3) * 0.45, .fill = 0.9, .age = (double)seed / 6., .seed = seed, .with = with, .only = {.is = SHOP_ONLY_ALL}};
        if (room_split(&m, &p, &w)) give_up("something of a haunted house is refused");
        Lying lie = {0}; Mesh all = all_of(&m, &p, &w, &lie); D3 lo = d3(9., 9., 9.), hi = d3(-9., -9., -9.); bool lined = false, hangs = false;
        for (size_t i = 0; i < w.parts.n; i++) { lined |= !strcmp(w.parts.p[i].mat, "Liner"); hangs |= !strcmp(w.parts.p[i].mat, "Paperback"); }
        for (size_t i = 0; i < lie.n; i++) for (int c = 0; c < 3; c++) { lo.c[c] = least(lo.c[c], lie.p[i].lo.c[c]); hi.c[c] = most(hi.c[c], lie.p[i].hi.c[c]); }
        if (k == 0) {
            if (!lined) give_up("a fridge has no inside");
            BuiltLooks l = built_looks(&m, &all); const Ids *part = &mesh_layer(&all, "part")->data.u32;
            for (size_t j = 0; j < l.n; j++) if (!strcmp(l.p[j].check, "floats")) { const Lies *o = &AT(lie, AT(*part, l.p[j].face)); wrong++; fprintf(stderr, "%s fridge %llu: %s, %s at %.3f %.3f %.3f to %.3f %.3f %.3f\n", STYLES[s], (unsigned long long)seed, l.p[j].message, o->mat, o->lo.c[0], o->lo.c[1], o->lo.c[2], o->hi.c[0], o->hi.c[1], o->hi.c[2]); }
        } else if (k == 1) {
            if (p.age < 0.35 ? hangs : p.age > 0.99 && !hangs) { fprintf(stderr, "%s, age %.2f\n", STYLES[s], p.age); give_up("paper hangs off a new wall, or none off an old one"); }
            if (lo.c[2] < -1e-3 || hi.c[2] > 2.8 + 1e-3 || lo.c[0] < -1.5 - 0.01 - 1.5 || hi.c[0] - lo.c[0] > 3. + 0.01) { fprintf(stderr, "%s %llu: %.3f to %.3f, %.3f to %.3f\n", STYLES[s], (unsigned long long)seed, lo.c[0], hi.c[0], lo.c[2], hi.c[2]); give_up("paper goes past its wall"); }
        } else if (k == 2) {
            if (lo.c[0] < -0.71 || hi.c[0] > 0.71 || lo.c[2] < -0.01 || hi.c[2] > 0.91) give_up("a web goes past its opening");
        } else if (lo.c[0] < -0.02 || hi.c[1] > 0.02 || hi.c[2] > 0.02) { fprintf(stderr, "%s %llu: x from %.3f, y to %.3f, z to %.3f\n", STYLES[s], (unsigned long long)seed, lo.c[0], hi.c[1], hi.c[2]); give_up("a cobweb goes into the wall"); }
        many++; mem_close(&m);
    }
    if (wrong) give_up("something in a fridge hangs in the air");
    printf("%zu of a haunted house: fridges with an inside, paper, webs\n", many);
}
static void joined(void) {
    size_t many = 0, wrong = 0;
    laid(); haunted();
    for (size_t i = 0; i < COUNT(SORTS); i++) for (size_t s = 0; s < COUNT(STYLES); s++) for (const char *k = SORTS[i].kinds; *k;) {
        size_t n = strcspn(k, " "); Mem m; mem_open(&m); RRoomPiece p = usual_piece(&SORTS[i], (Text){k, n}, STYLES[s], 1); RoomWhole w;
        if (room_split(&m, &p, &w)) give_up("a usual piece is refused");
        Lying lie = {0}; Mesh all = all_of(&m, &p, &w, &lie); BuiltLooks l = built_looks(&m, &all); const Ids *part = &mesh_layer(&all, "part")->data.u32;
        for (size_t j = 0; j < l.n; j++) if (!strcmp(l.p[j].check, "floats")) {
            const Lies *o = &AT(lie, AT(*part, l.p[j].face)); wrong++;
            fprintf(stderr, "%s %s %.*s: %s, of %s from %.3f %.3f %.3f to %.3f %.3f %.3f\n", STYLES[s], SORTS[i].what, (int)n, k, l.p[j].message, o->mat, o->lo.c[0], o->lo.c[1], o->lo.c[2], o->hi.c[0], o->hi.c[1], o->hi.c[2]);
        }
        many++; mem_close(&m);
        k += n + (k[n] == ' ');
    }
    if (wrong) give_up("something of a piece hangs in the air");
    printf("%zu pieces, nothing of them in the air\n", many);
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
    for (size_t i = 0; i < sizeof ROOMS / sizeof *ROOMS; i++) for (uint64_t s = 0; s < 6; s++) { RoomPlan p = {0}; Mem own; mem_open(&own); room_whole(&own, recipe_words(ROOMS[i]), (D2){{3. + (double)s, 4.}}, s, &p); items += p.items.n; mem_close(&own); }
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
    if (!strcmp(what, "pieces")) pieces(); else if (!strcmp(what, "spoilt")) spoilt(n); else if (!strcmp(what, "stuffs")) stuffs(); else if (!strcmp(what, "joined")) joined(); else race(n);
    return 0;
}
