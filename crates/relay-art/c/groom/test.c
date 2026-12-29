// Hair by itself, with no Rust round it, under the tools check.sh has: every kind on a person, its strands in a pose, its strips and coats with their
// pictures, its file for a game, its rows as they swing; then hair with words no one would say of it together, drawn by hand out of the head, on a
// body with no head, on a material that is not there.
//
// run: kinds 6 0
// run: kinds 6 1
// run: kinds 6 2
// run: kinds 6 3
// run: kinds 6 4
// run: kinds 6 5
// run: odd 6 0
// run: odd 6 1
// run: odd 6 2
// run: odd 6 3
// run: many 6 0
// threads: kinds 6 0
#include "groom/person.h"
#include "groom/abc.h"
#include "groom/cards.h"
#include "groom/near.h"
#include "groom/sway.h"
#include "tex/vec.h"

static size_t made, refused, strands;
/// What lets rows fall here: they hang as they grew, each bone a little turned in every frame.
static bool fall(const void *of, Mem *m, const Figure *f, const Figure *under, GroomFrees all, GroomRows rows, GroomSwayed *out, const char **why) {
    (void)under;
    if (of) { *why = "nothing falls"; return false; }
    TOLD(all);
    for (size_t i = 0; i < rows.n; i++) {
        const GroomRow *r = &AT(rows, i);
        for (size_t k = 0; k + 1 < r->nodes.n; k++) {
            Trs t = TRS_HERE;
            t.t = k ? sub(AT(r->nodes, k), AT(r->nodes, k - 1)) : AT(r->nodes, 0);
            PUSH(m, out->joints, ((Joint){"hair", k ? f->joints.n + out->joints.n - 1 : r->holder, t}));
        }
    }
    for (size_t c = 0; c < out->clips.n; c++) for (size_t k = 0; k < AT(out->clips, c).n; k++) for (size_t j = 0; j < out->joints.n; j++) {
        Trs t = AT(out->joints, j).rest;
        t.r = quat_between(v3(0.f, 0.f, 1.f), unit(v3(0.02f * (float)k, 0.01f, 1.f)));
        PUSH(m, AT(AT(out->clips, c), k), t);
    }
    return true;
}
/// A figure whose lists are its own, in `m`: they grow.
static Figure own_of(Mem *m, const Figure *f) {
    Flags all = {0};
    SIZED(m, all, faces_of(&f->mesh));
    FILL(all, true);
    Figure o = groom_faces(m, f, all);
    o.mats = (Words){0};
    for (size_t i = 0; i < f->mats.n; i++) PUSH(m, o.mats, AT(f->mats, i));
    return o;
}
static void asked(Mem *m, const Figure *bare, Grooms all, unsigned threads, bool game) {
    Figure f = *bare;
    f.grooms = all;
    const Pose rest = rig_rest(m, &f);
    Clip clip = {.name = "still", .fps = 30.f};
    for (int k = 0; k < 3; k++) { Pose p = {0}; SIZED(m, p, rest.n); copy(p.p, rest.p, rest.n * sizeof *p.p); PUSH(m, clip.frames, p); }
    f.clips = (Clips){0};
    PUSH(m, f.clips, clip);
    Xfs moves = {0};
    Trs t = TRS_HERE;
    t.r = quat_between(v3(0.f, 0.f, 1.f), unit(v3(0.1f, 0.05f, 1.f)));
    for (size_t j = 0; j < f.joints.n; j++) { const Xf x = trs_xf(&t); PUSH(m, moves, x); }
    Floats amounts = {0};
    for (size_t k = 0; k < f.morphs.n; k++) PUSH(m, amounts, k % 2 ? 0.5f : 0.f);
    for (size_t i = 0; i < all.n; i++) {
        const Groom *g = AT(all, i);
        const GroomLines l = groom_lines(m, g, moves, amounts, 3, threads);
        TOLD(l.s.at); TOLD(l.s.wide); TOLD(l.lock);
        for (size_t k = 0; k < l.s.at.n; k++) for (int c = 0; c < 3; c++) if (!isfinite(AT(l.s.at, k).c[c])) bad("a strand that goes nowhere");
        strands += g->roots.n;
        const RecipeKey k = groom_near_on(&(RecipeKey){{(uint8_t)i}}, &f);
        told(&k, sizeof k);
        if (g->has_room) { GroomBefores kept = {0}; PUSH(m, kept, ((GroomBefore){k, groom_near_within(&f, g->room, threads), g})); if (!groom_near_again(kept, &f, 1)) bad("it is not known again"); }
    }
    GroomSwayed s;
    const char *why = NULL;
    if (!groom_swayed(m, &f, &(GroomFall){NULL, fall}, threads, &s, &why)) bad(why);
    for (size_t i = 0; i < s.hang.n; i++) for (size_t k = 0; k < AT(s.hang, i).n; k++) for (int c = 0; c < HANGS; c++) told(&AT(AT(s.hang, i), k).c[c].by, sizeof(float));
    if (s.joints.n && groom_swayed(m, &f, &(GroomFall){&f, fall}, threads, &s, &why)) bad("what does not fall swung");
    // ---- as a game has it
    if (!game) return;
    double less[1] = {0.4};
    const GroomCardsList cards = groom_cards_all(m, "H", &f, all, (Reals){less, 1, 1}, (RU32Opt){true, 1500}, &(GroomCardsWith){NULL, NULL, threads});
    Figure whole = own_of(m, &f), lods[1] = {own_of(m, &f)};
    for (size_t i = 0; i < cards.n; i++) {
        const GroomCards *c = &AT(cards, i);
        for (size_t k = 0; k < c->lods.n; k++) { TOLD(AT(c->lods, k).at); TOLD(AT(c->lods, k).tris); }
        for (size_t k = 0; k < c->files.n; k++) TOLD(AT(c->files, k).png);
        groom_cards_onto(m, c, &whole, lods, 1);
    }
    TOLD(whole.mesh.at);
    Bytes file = {0};
    Json said;
    if (groom_written(m, &f, threads, &file, &said)) TOLD(file);
    Figure guides;
    if (groom_guides(m, &f, &guides)) TOLD(guides.mesh.at);
}
static RGroomRecipe usual(Mem *m, const char *kind, float thick) {
    RGroomRecipe r;
    if (!groom_usual(m, kind, &r)) bad("a kind there is");
    r.style.strands = to_u32((float)r.style.strands * thick);
    r.style.wide = 60.f;
    if (!strcmp(kind, "fur")) { r.on = (RTextOpt){true, text_of("Skin")}; r.style.strands = 3000; r.metres.c[0] = (RRealOpt){true, 0.02}; }
    return r;
}
/// Hair as it is kept on the disk: the same again, and cut short or changed it is none, or another.
static void shelved(const Groom *g) {
    Mem own;
    mem_open(&own);
    Bytes a = {0}, b = {0};
    Groom *now;
    groom_near_pack(&own, &a, g);
    if (!groom_near_unpack(&own, &a, &now)) bad("hair that was written down");
    groom_near_pack(&own, &b, now);
    if (a.n != b.n || memcmp(a.p, b.p, a.n)) bad("the same hair again");
    for (int i = 0; i < 8; i++) {
        size_t cap = 0;
        Bytes x = {mem_grow(&own, NULL, &cap, a.n, 1), a.n, a.n};
        memcpy(x.p, a.p, a.n);
        if (i % 2) x.n = (size_t)((float)a.n * chance()) % a.n; else x.p[(size_t)((float)(i % 4 ? a.n : 700) * chance()) % a.n] ^= (uint8_t)(1 << i);
        if (groom_near_unpack(&own, &x, &now) && i % 2) bad("hair cut short is none");
    }
    mem_close(&own);
}
static void one(const Figure *f, const HumanRecipe *h, const RGroomRecipe *r, const GroomWith *with, bool may_fail, bool game) {
    Mem own;
    mem_open(&own);
    Groom *g = NULL;
    const char *why = NULL;
    if (groom_grow(&own, r, f, f, h, with, &g, &why)) {
        TOLD(g->guides);
        Grooms all = {0};
        PUSH(&own, all, g);
        asked(&own, f, all, with->threads, game);
        shelved(g);
        made++;
    } else {
        refused++;
        if (!may_fail) { printf("%.*s: ", (int)r->kind.n, r->kind.p); bad(why); }
        told(why, strlen(why));
    }
    mem_close(&own);
}
static float maybe(float x, float lo, float hi) { return die(4) ? x : lo + (hi - lo) * chance(); }
static void odd(Mem *m, const Figure *f, const HumanRecipe *h, const GroomWith *with, int part) {
    static const char *const PLACES[9] = {"top", "sides", "back", "front", "nape", "left", "right", "", "no such place"};
    dice = 11 + (uint32_t)part * 5;
    for (int i = 0; i < 8; i++) {
        const uint32_t k = die(30);
        const float thick = 0.02f + 0.05f * chance();
        RGroomRecipe r = usual(m, k < 22 ? groom_HAIR[k] : groom_OTHER[k - 22], thick);
        RStyle *s = &r.style;
        for (int c = 0; c < 4; c++) if (!die(5)) { const double x = (double)chance(); r.metres.c[c] = (RRealOpt){true, die(4) ? x * 0.5 : x * 10.}; }
        s->back = maybe(s->back, 0.f, 1.4f); s->part = maybe(s->part, -5.5f, 5.5f); s->under = maybe(s->under, 0.f, 1.f); s->layers = maybe(s->layers, 0.f, 1.f);
        s->frizz = maybe(s->frizz, 0.f, 2.f); s->fringe = maybe(s->fringe, 0.f, 12.f); s->wisps = maybe(s->wisps, 0.f, 1.f); s->stand = maybe(s->stand, 0.f, 6.f);
        s->tied = maybe(s->tied, 0.f, 1.f); s->fly = maybe(s->fly, 0.f, 1.f); s->stray = maybe(s->stray, 0.f, 5.f);
        const V3 w = chances(), blow = chances(), way = chances();
        if (!die(4)) s->wave = (V2){{w.c[0] * 3.f, 1.f + w.c[1] * 9.f}};
        if (!die(4)) s->curl = (V2){{w.c[2] * 2.f, 0.5f + w.c[1] * 4.f}};
        r.wind = die(3) ? (D3){{0., 0., 0.}} : (D3){{(double)blow.c[0] * 40. - 20., (double)blow.c[1] * 40. - 20., (double)blow.c[2] * 9.}};
        r.way = die(4) ? (D3){{0., 0., 0.}} : (D3){{(double)way.c[0] - .5, (double)way.c[1] - .5, (double)way.c[2] - .5}};
        r.float_ = !die(6);
        r.seed = die(1000);
        RTexts places = {0};
        for (uint32_t c = die(3) ? 0 : 1 + die(3); c; c--) PUSH(m, places, text_of(PLACES[die(9)]));
        r.places = places;
        if (!die(4)) {
            RV3sMany lines = {0};
            for (uint32_t c = 1 + die(3); c; c--) { V3s l = {0}; for (uint32_t j = 2 + die(5); j; j--) { const V3 p = add(chances(), v3(-0.5f, -0.5f, 1.f)); PUSH(m, l, p); } PUSH(m, lines, l); }
            r.lines = lines;
        }
        if (!die(6)) r.on = (RTextOpt){true, text_of(die(2) ? "Head" : "no such material")};
        one(f, h, &r, with, true, i % 4 == 0);
    }
    // No head, no skin, no bones.
    const RGroomRecipe r = usual(m, "bob", 0.02f);
    HumanRecipe none = *h;
    none.without = (Words){0};
    PUSH(m, none.without, "head");
    const char *why = NULL;
    const Figure *cut = person(m, with->lore, &none, with->threads, &why);
    if (cut) one(cut, &none, &r, with, true, false);
    Figure g = *f;
    g.mesh.corners.n = 0;
    g.mesh.from.n = 1;
    one(&g, h, &r, with, true, false);
    g.joints.n = 0;
    one(&g, h, &r, with, true, false);
}
/// Asked for more strands than there may be, it says how much thinner would do: and so much thinner does.
static void many(Mem *m, const GroomWith *with) {
    static const struct { const char *kind, *body; float thick; double height; } OF[4] = {{"fur", "goblin", 1.f, 0.}, {"fur", "goblin", .4f, 0.}, {"fur", "human", .5f, 0.}, {"bob", "human", 4.f, 0.}};
    for (int i = 0; i < 4; i++) {
        HumanRecipe h = of_kind(OF[i].body, 5000);
        const char *why = NULL;
        const Figure *f = person(m, with->lore, &h, with->threads, &why);
        if (!f) bad(why);
        float thick = OF[i].thick;
        for (int again = 0; again < 2; again++) {
            RGroomRecipe r;
            if (!groom_usual(m, OF[i].kind, &r)) bad("a kind there is");
            // As the recipe's groom() has it.
            r.style.strands = to_u32((float)r.style.strands * thick);
            if (r.style.strands == 0) { r.style.wide /= mostf(sqrtf(thick), 0.3f); r.on = (RTextOpt){true, text_of("Skin")}; }
            Mem own;
            mem_open(&own);
            Groom *g = NULL;
            why = NULL;
            const bool good = groom_grow(&own, &r, f, f, &h, with, &g, &why);
            if (good) printf("%s on a %s at %.2f: grown\n", OF[i].kind, OF[i].body, (double)thick);
            else {
                printf("%s on a %s at %.2f: %s\n", OF[i].kind, OF[i].body, (double)thick, why);
                const char *at = strstr(why, "thick=");
                if (strstr(why, "m2 at most")) { mem_close(&own); break; }
                if (again || !at) { puts("what it says does not do"); exit(1); }
                thick = strtof(at + 6, NULL);
            }
            mem_close(&own);
            if (good) break;
        }
    }
}
int main(int n, char **a) {
    if (n < 4) return 1;
    const unsigned threads = (unsigned)atoi(a[2]);
    const int part = atoi(a[3]);
    Mem mem, *m = &mem;
    mem_open(m);
    const HeadLore *l = skull_lore(m, threads);
    const GroomWith with = {.lore = l, .ground = l->ground, .threads = threads};
    const char *why = NULL;
    HumanRecipe h = of_kind("human", 5000);
    PUSH(m, h.shapes, "smile");
    PUSH(m, h.shapes, "blink");
    const Figure *f = person(m, l, &h, threads, &why);
    if (!f) bad(why);
    if (!strcmp(a[1], "many")) { many(m, &with); mem_close(m); return 0; }
    if (!strcmp(a[1], "odd")) odd(m, f, &h, &with, part);
    else for (int i = part; i < 30; i += 6) { const RGroomRecipe r = usual(m, i < 22 ? groom_HAIR[i] : groom_OTHER[i - 22], 0.03f);            /* a mane is a beast's */ one(f, &h, &r, &with, i == 29, i / 6 % 3 == part % 3); }
    printf("%zu made of %zu strands, %zu refused, %016llx\n", made, strands, refused, (unsigned long long)sum);
    mem_close(m);
    return 0;
}
