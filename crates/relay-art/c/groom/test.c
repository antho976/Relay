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
// run: apart 6 0
// threads: kinds 6 0
#include <float.h>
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
/// A body with a second one beside it, turned and larger, as one that was taken apart is told of: what grows on the second is what grows on the first, moved
/// with it, and hangs on its own bones. Of one whose head is gone there is a reason and no hair in the air.
static const V3 BESIDE = {{2.f, 0.1f, 0.3f}};
static GroomWas beside_by(const void *of, uint32_t k) {
    (void)of;
    if (!k) return (GroomWas){0};
    const float c = cosf(0.7f), s = sinf(0.7f);
    return (GroomWas){.is = true, .from = BESIDE, .here = {v3(c, 0.f, -s), v3(0.f, 1.f, 0.f), v3(s, 0.f, c)}, .there = {v3(1.f, 0.f, 0.f), v3(0.f, 1.f, 0.f), v3(0.f, 0.f, 1.f)}, .large = 0.8f};
}
static uint32_t beside_which(const void *of, V3 p) { (void)of; return p.c[0] > 1.f; }
static uint32_t gone_which(const void *of, V3 p) { (void)of; (void)p; return 0; }
static size_t held_most(const Hang *h) { int k = 0; for (int i = 1; i < HANGS; i++) if (h->c[i].by > h->c[k].by) k = i; return h->c[k].bone; }
static void apart(Mem *m, const Figure *f, const HumanRecipe *h, const GroomWith *plain) {
    static const char *const KIND[7] = {"lashes", "brows", "buzz", "short", "bob", "ponytail", "long"};
    const size_t points = f->mesh.at.n, corners = f->mesh.corners.n, joints = f->joints.n; const GroomWas w = beside_by(NULL, 1);
    Figure two = *f;
    two.mesh = mesh_copy(m, &f->mesh);
    mesh_add(m, &two.mesh, &f->mesh);
    two.skin = (Hangs){0}; two.joints = (Joints){0}; two.morphs = (Morphs){0};
    for (size_t v = 0; v < points; v++) PUSH(m, two.skin, AT(f->skin, v));
    for (size_t j = 0; j < joints; j++) PUSH(m, two.joints, AT(f->joints, j));
    if (two.mesh.at.n != 2 * points || two.mesh.corners.n != 2 * corners) bad("two bodies are not one and one");
    for (size_t v = 0; v < points; v++) {
        const V3 p = AT(f->mesh.at, v);
        Hang on = AT(f->skin, v);
        AT(two.mesh.at, points + v) = add(w.from, mul(add(add(mul(w.here[0], p.c[0]), mul(w.here[1], p.c[1])), mul(w.here[2], p.c[2])), 1.f / w.large));
        for (int k = 0; k < HANGS; k++) if (on.c[k].by > 0.f) on.c[k].bone = (uint16_t)(on.c[k].bone + joints);
        PUSH(m, two.skin, on);
    }
    for (size_t j = 0; j < joints; j++) { Joint x = AT(f->joints, j); x.name = rig_words(m, "%s_2", x.name); if (x.parent != NO_BONE) x.parent += joints; PUSH(m, two.joints, x); }
    const GroomMoved moved = {NULL, 1, beside_which, beside_by}, still = {NULL, 0, gone_which, beside_by};
    GroomWith with = *plain; with.moved = &moved;
    for (size_t i = 0; i < sizeof KIND / sizeof *KIND; i++) {
        Mem own; Groom *one_ = NULL, *both = NULL; const char *why = NULL; const RGroomRecipe r = usual(m, KIND[i], 0.03f);
        mem_open(&own);
        if (!groom_grow(&own, &r, f, f, h, plain, &one_, &why) || !groom_grow(&own, &r, &two, &two, h, &with, &both, &why)) { printf("%s: ", KIND[i]); bad(why); }
        size_t by[2] = {0}, wrong = 0, roots[2] = {0}; const size_t n = both->n; float off = 0.f, ends[2] = {0};
        for (size_t x = 0; x * n < both->guides.n; x++) {
            const V3 *at = SPAN(both->guides, x * n, n); const bool second = at[0].c[0] > 1.f;
            by[second]++;
            wrong += (held_most(&AT(both->hang, x * n)) >= joints) != second;
            // Where its root and its end are beside its own head: on both the same but for how it falls.
            V3 end[2] = {at[0], at[n - 1]};
            for (int k = 0; k < 2 && second; k++) { const V3 d = sub(end[k], w.from); end[k] = mul(v3(dot(d, w.here[0]), dot(d, w.here[1]), dot(d, w.here[2])), w.large); }
            ends[second] += end[1].c[1];
            if (!i) { float least = FLT_MAX; for (size_t y = 0; y * n < one_->guides.n; y++) least = leastf(least, len(sub(AT(one_->guides, y * n), end[0]))); off = mostf(off, least); }
        }
        for (size_t x = 0; x < both->roots.n; x++) roots[AT(both->roots, x).at.c[0] > 1.f]++;
        printf("%s: %zu guides alone, %zu and %zu of two, %zu and %zu strands, ends %.3f and %.3f back, %.2f mm off\n", KIND[i], one_->guides.n / n, by[0], by[1], roots[0], roots[1], (double)(ends[0] / (float)by[0]), (double)(ends[1] / (float)by[1]), (double)off * 1e3);
        if (wrong) bad("hair of one head hangs on the other");
        if (!by[0] || by[1] > 2 * by[0] || by[0] > 2 * by[1] || roots[1] > 2 * roots[0] || roots[0] > 2 * roots[1]) bad("one head has much more hair than the other");
        if (off > 1e-3f) bad("lashes are not on the lids they were on");
        if (fabsf(ends[0] / (float)by[0] - ends[1] / (float)by[1]) > 0.03f) bad("the hair of one head goes another way than that of the other");
        shelved(both);
        mem_close(&own);
    }
    // Its head was taken off: what is left has skin as far as the shoulders.
    Figure none = *f;
    Flags low = {0};
    for (size_t t = 0; t < faces_of(&f->mesh); t++) {
        bool is = true;
        for (size_t k = AT(f->mesh.from, t); k < AT(f->mesh.from, t + 1); k++) is &= AT(f->mesh.at, AT(f->mesh.corners, k)).c[2] < 1.3f;
        PUSH(m, low, is);
    }
    none.mesh = mesh_keep(m, &f->mesh, low);
    none.skin = (Hangs){0}; none.morphs = (Morphs){0};
    for (size_t v = 0; v < none.mesh.at.n; v++) PUSH(m, none.skin, AT(f->skin, 0));
    with.moved = &still;
    for (size_t i = 0; i < 2; i++) {
        Mem own; Groom *g = NULL; const char *why = NULL; const RGroomRecipe r = usual(m, KIND[i], 0.03f);
        mem_open(&own);
        if (groom_grow(&own, &r, &none, &none, h, &with, &g, &why)) { printf("%s: ", KIND[i]); bad("grown on a head that is not there"); }
        printf("%s with no head: %s\n", KIND[i], why);
        mem_close(&own);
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
    if (!strcmp(a[1], "apart")) { apart(m, f, &h, &with); mem_close(m); return 0; }
    if (!strcmp(a[1], "odd")) odd(m, f, &h, &with, part);
    else for (int i = part; i < 30; i += 6) { const RGroomRecipe r = usual(m, i < 22 ? groom_HAIR[i] : groom_OTHER[i - 22], 0.03f);            /* a mane is a beast's */ one(f, &h, &r, &with, i == 29, i / 6 % 3 == part % 3); }
    printf("%zu made of %zu strands, %zu refused, %016llx\n", made, strands, refused, (unsigned long long)sum);
    mem_close(m);
    return 0;
}
