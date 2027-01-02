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
// run: own 1 0
// run: own 1 1
// run: own 1 2
// run: own 1 3
// run: own 1 4
// run: own 1 5
// run: own 6 0
// run: own 6 1
// run: own 6 2
// run: own 6 3
// run: own 6 4
// run: own 6 5
// run: fleece 4 0
// run: fleece 4 1
// threads: kinds 6 0
// threads: fleece 4 0
// threads: fleece 4 1
#include <float.h>
#include "groom/skein.h"
#include "groom/crop.h"
#include "groom/person.h"
#include "groom/abc.h"
#include "groom/cards.h"
#include "groom/locks.h"
#include "groom/edge.h"
#include "groom/fleece.h"
#include "groom/weft.h"
#include "groom/swath.h"
#include "groom/near.h"
#include "groom/sway.h"
#include "tex/vec.h"
#include "model/npz.h"
#define chance chance_of                                        // person.h has one too
#include "groom/strip.h"
#include "file/png.h"
#undef chance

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
    const GroomCardsList cards = groom_cards_all(m, "H", &f, all, (Reals){less, 1, 1}, (RU32Opt){true, 1500}, &(GroomCardsWith){NULL, NULL, threads, false});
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
    // By a guide that is not there, with a list too short, with skin that asks for a point that is not there: none too.
    for (int i = 0; i < 5; i++) {
        Groom x = *g;
        GroomCap cap = g->cap ? *g->cap : (GroomCap){0};
        Bytes b = {0};
        GroomRoots roots = {0};
        Tris tris = {0};
        for (size_t k = 0; k < g->roots.n; k++) PUSH(&own, roots, AT(g->roots, k));
        for (size_t k = 0; k < cap.tris.n; k++) PUSH(&own, tris, AT(cap.tris, k));
        if (i == 0) { if (!roots.n || g->guides.n / g->n > 65535) continue; AT(roots, roots.n / 2).by[1] = 65535; x.roots = roots; }
        if (i == 1) { if (!x.roof.n) continue; x.roof.n--; }
        if (i == 2) { if (!roots.n) continue; AT(roots, roots.n - 1).part = 4000000000u; x.roots = roots; }
        if (i == 3) { if (!tris.n) continue; AT(tris, tris.n - 1).v[2] = (uint32_t)cap.at.n; cap.tris = tris; x.cap = &cap; }
        if (i == 4) { if (!roots.n || !g->locks[1].n) continue; AT(roots, 0).lock[1] = (uint32_t)g->locks[1].n; x.roots = roots; }
        groom_near_pack(&own, &b, &x);
        if (groom_near_unpack(&own, &b, &now)) bad("hair that goes by what is not there is none");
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
/// Hair by a maker's own numbers, over the body itself: grown, drawn, as strips and for Unreal; and every way its file can be wrong, told.
typedef struct { const char *name; const void *p; size_t rows, deep, each; char kind; size_t size; } Has;
static Bytes arrays(Mem *m, const Has *h, size_t n) {
    ImportArray of[15];
    for (size_t i = 0; i < n; i++) { SPOT(of, i) = (ImportArray){.p = h[i].p, .rows = h[i].rows, .deep = h[i].deep, .each = h[i].each, .kind = h[i].kind, .size = h[i].size}; snprintf(of[i].name, sizeof of[i].name, "%s", h[i].name); }
    return import_npz_of(m, of, n);
}
static void not_read(Mem *m, const Bytes *b, const char *says) {
    GroomOwn o;
    const char *why = NULL;
    if (groom_own_read(m, b->p, b->n, "coat", &o, &why)) bad(says);
    if (!strstr(why, says)) { printf("it says: %s\nand not: %s\n", why, says); exit(1); }
}
/// One triangle in a .glb with hair at its points.
static Bytes glb_of(Mem *m, const char *length, bool turned) {
    const float at[27] = {0.f, 0.f, 0.f, 0.1f, 0.f, 0.f, 0.f, 0.1f, 0.f, 0.01f, 0.02f, 0.03f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f, 0.f, 1.f, 0.f};
    const char *json = rig_words(m, "{\"asset\":{\"version\":\"2.0\"},\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0%s}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"%s\":1,\"_LIE\":2}}]}],\"buffers\":[{\"byteLength\":84}],"
        "\"bufferViews\":[{\"buffer\":0,\"byteLength\":84}],\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\",\"min\":[0,0,0],\"max\":[0.1,0.1,0]},"
        "{\"bufferView\":0,\"byteOffset\":36,\"componentType\":5126,\"count\":3,\"type\":\"SCALAR\"},{\"bufferView\":0,\"byteOffset\":48,\"componentType\":5126,\"count\":3,\"type\":\"VEC3\"}]}", turned ? ",\"rotation\":[0,0,0.70710678,0.70710678]" : "", length);
    const uint32_t long_ = (uint32_t)strlen(json), whole = (long_ + 3) / 4 * 4, head[5] = {0x46546c67, 2, 12 + 8 + whole + 8 + 84, whole, 0x4e4f534a}, bin[2] = {84, 0x004e4942};
    Bytes b = {0};
    bytes_put(m, &b, head, sizeof head);
    bytes_put(m, &b, json, long_);
    bytes_put(m, &b, "   ", whole - long_);
    bytes_put(m, &b, bin, sizeof bin);
    bytes_put(m, &b, at, 84);
    return b;
}
/// Locks a maker drew: hairs and strips of the same ones, alike on one thread and on many, never more triangles than may be, none at all, and one that is a point.
static void locked(Mem *m, const Figure *f, const Has *locks_, const GroomWith *with) {
    const float curl[6] = {0.f, 0.2f, 0.5f, 1.f, 0.f, 0.f}, wide[6] = {0.01f, 0.02f, 0.03f, 0.04f, 0.05f, 0.001f};
    float still[6][5][3];
    for (int i = 0; i < 6; i++) for (int k = 0; k < 5; k++) for (int c = 0; c < 3; c++) still[i][k][c] = AT(f->mesh.at, (size_t)i * 31).c[c];
    const Has first[] = {*locks_, {"curl", curl, 6, 1, 1, 'f', 4}, {"lock", wide, 6, 1, 1, 'f', 4}}, point[] = {{"locks", still, 6, 5, 3, 'f', 4}};
    const Bytes files[] = {arrays(m, first, 3), arrays(m, point, 1)};
    for (int i = 0; i < 2; i++) {
        GroomOwn o;
        const char *why = NULL;
        if (!groom_own_is(files[i].p, files[i].n) || !groom_own_read(m, files[i].p, files[i].n, "coat", &o, &why)) bad(why ? why : "locks are hair of a maker's own");
        if (!o.locks || o.points != 5) bad("locks that are read as something else");
        for (size_t tris = 0; tris <= 300; tris += 100) {
            GroomLocked l[2];
            for (unsigned k = 0; k < 2; k++) groom_locks(m, &o, &f->mesh, &(GroomLocksWith){.strands = 900, .seed = 4, .vary = 0.3f, .threads = k ? with->threads : 1}, &l[k]);
            GroomWefts s[2];
            for (unsigned k = 0; k < 2; k++) s[k] = groom_crop(m, &l[k].even, &(GroomWeftWith){.tris = tris, .seed = 4, .threads = k ? with->threads : 1});
            if (s->tris.n > tris || (!i && tris == 300 && !s->tris.n)) bad("strips of locks beyond their triangles, or none");
            // A lock that is a point has no room for any.
            const size_t many_ = i ? 0 : 900;
            if (l->many != many_ || l->hairs.counts.n != many_) bad("not the hairs of locks that were asked for");
            for (size_t q = 0; q < l->hairs.at.n; q++) if (!isfinite(len(AT(l->hairs.at, q)))) bad("a hair of a lock that is nowhere");
            for (size_t q = 0; q < s->at.n; q++) if (!isfinite(len(AT(s->at, q)))) bad("a strip of a lock that is nowhere");
            if (l[0].hairs.at.n != l[1].hairs.at.n || (l->hairs.at.n && memcmp(l[0].hairs.at.p, l[1].hairs.at.p, l->hairs.at.n * sizeof(V3))) || s[0].at.n != s[1].at.n || (s->at.n && memcmp(s[0].at.p, s[1].at.p, s->at.n * sizeof(V3)))) bad("locks are not alike on one thread and on many");
        }
    }
}
/// Bodies of lines side by side: a curtain, a tail with its last line on its first, a coil that winds, two that are nothing, one whose lines lie in no order and one that has a line
/// from its tip to its root. Every number is one, no more triangles than were asked for, and one thread lays them as many do.
static void swathed(Mem *m, const Figure *f, const GroomWith *with) {
    enum { SHEETS = 7, ACROSS = 9, LONG = 14 };
    const V3 top = v3(0.f, -0.05f, 1.75f);
    GroomSwathed o = {0};
    for (uint32_t s = 0; s < SHEETS; s++) {
        PUSH(m, o.of, ((GroomSwath){.first = o.at.n, .nth = o.root.n, .lines = ACROSS, .points = LONG, .ends = s == 2 ? 0.f : 1.f, .lock = s ? -1.f : 0.02f, .fly = 1.f, .wide = s ? 8e-5f : 0.002f}));
        for (uint32_t i = 0; i < ACROSS; i++) {
            const uint32_t at = s == 5 ? i * 4 % ACROSS : i;
            for (uint32_t k = 0; k < LONG; k++) {
                const float a = (float)at / (float)(ACROSS - 1), t = (float)(s == 6 && i == 4 ? LONG - 1 - k : k) / (float)(LONG - 1), round_ = 6.2831853f * (float)(i % (ACROSS - 1)) / (float)(ACROSS - 1);
                V3 p = add(top, v3(0.3f * a - 0.15f, 0.12f - 0.05f * t, 0.1f - 0.4f * t));
                if (s == 1) p = add(top, v3(0.03f * cosf(round_), -0.15f - 0.1f * t + 0.03f * sinf(round_), -0.3f * t));
                if (s == 2) p = add(top, v3((0.04f + 0.008f * cosf(round_)) * cosf(9.f * t), (0.04f + 0.008f * cosf(round_)) * sinf(9.f * t), 0.2f + 0.05f * t + 0.008f * sinf(round_)));
                if (s == 3) p = top;
                if (s == 4) p = add(top, v3(0.f, 0.f, 0.1f * t));
                PUSH(m, o.at, p);
            }
            PUSH(m, o.root, s % 2 ? v3(0.1f, 0.05f, 0.02f) : v3(0.4f, 0.3f, 0.2f));
            PUSH(m, o.tip, s % 2 ? v3(0.2f, 0.1f, 0.05f) : v3(0.4f, 0.3f, (float)i / (float)ACROSS));
        }
    }
    const GroomSwaths all = o.of;
    static const struct { size_t from, n, tris; } ASKS[] = {{0, 3, 6000}, {0, 5, 200}, {0, 7, 20000}, {3, 2, 5000}, {5, 1, 4000}, {6, 1, 4000}};
    for (size_t i = 0; i < sizeof ASKS / sizeof *ASKS; i++) {
        GroomSwathes l[2];
        const size_t n = SPOT(ASKS, i).n, tris = SPOT(ASKS, i).tris;
        o.of = (GroomSwaths){SPAN(all, SPOT(ASKS, i).from, n), n, n};
        for (unsigned k = 0; k < 2; k++) groom_swathes(m, &o, &f->mesh, &(GroomSwathWith){.tris = tris, .strands = 700, .seed = 3, .vary = 0.25f, .hairs = true, .threads = k ? with->threads : 1}, &l[k]);
        const GroomSwathes *x = l;
        if (i == 3) { if (x->side || x->tris.n || x->many) bad("hair of bodies that have no room"); continue; }
        if (x->tris.n > tris || x->tris.n * 10 < tris * 8) bad("a body of hair has not the triangles it may have");
        int low = 255, high = 0;
        for (size_t q = 1; q < x->normal.n; q += 3) { low = AT(x->normal, q) < low ? AT(x->normal, q) : low; high = AT(x->normal, q) > high ? AT(x->normal, q) : high; }
        if (low > 115 || high < 140) bad("combed hairs all throw the light the same way along themselves");
        if (x->many != 700 || x->hairs.counts.n != 700) bad("not the hairs of a body that were asked for");
        for (size_t q = 0; q < x->at.n; q++) if (!isfinite(len(AT(x->at, q)))) bad("a strip on a body that is nowhere");
        for (size_t q = 0; q < x->hairs.at.n; q++) if (!isfinite(len(AT(x->hairs.at, q)))) bad("a hair of a body that is nowhere");
        for (size_t q = 0; q < x->uv.n; q++) if (!(fabsf(len(AT(x->n, q)) - 1.f) < 1e-3f) || !(AT(x->uv, q).c[0] >= 0.f && AT(x->uv, q).c[0] <= 1.f && AT(x->uv, q).c[1] >= 0.f && AT(x->uv, q).c[1] <= 1.f)) bad("a corner of a strip looks nowhere, or lies outside its picture");
        if ((x->crossed != SIZE_MAX) != (i == 2 || i > 3) || x->backward != (i == 5)) bad("lines side by side are told to cross, or those that do are not");
        if (l[1].at.n != x->at.n || memcmp(l[1].at.p, x->at.p, x->at.n * sizeof(V3)) || memcmp(l[1].color.p, x->color.p, x->color.n) || l[1].hairs.at.n != x->hairs.at.n || memcmp(l[1].hairs.at.p, x->hairs.at.p, x->hairs.at.n * sizeof(V3))) bad("a body of hair is not alike on one thread and on many");
    }
}
/// `part`: the one of three files that is grown, or 3: locks by themselves, 4: swathes, 5: what is wrong in one.
static void own(Mem *m, const Figure *f, const HumanRecipe *h, const GroomWith *with, int part) {
    const size_t n = f->mesh.at.n, t = faces_of(&f->mesh);
    Tris tris = {0};
    Floats length = {0}, share_ = {0}, wide_ = {0}, lock = {0}, wave = {0};
    V3s lie = {0}, color = {0}, twice = {0};
    // Its corners are four a face, or three.
    for (size_t i = 0; i < t; i++) { const uint32_t a = AT(f->mesh.from, i), z = AT(f->mesh.from, i + 1); for (uint32_t k = a + 2; k < z; k++) PUSH(m, tris, ((Tri){{AT(f->mesh.corners, a), AT(f->mesh.corners, k - 1), AT(f->mesh.corners, k)}})); }
    for (size_t i = 0; i < n; i++) {
        const float z = AT(f->mesh.at, i).c[2];
        PUSH(m, length, z > 1.2f ? 0.03f : z > 0.8f ? 0.008f : 0.f);
        PUSH(m, share_, chance());
        PUSH(m, wide_, 9e-5f);
        PUSH(m, lock, z > 1.2f ? 0.012f : 0.f);
        PUSH(m, wave, 0.012f);
        PUSH(m, lie, v3(0.f, 0.4f, -1.f));
        PUSH(m, color, v3(chance(), 0.5f, 0.2f));
    }
    for (size_t i = 0; i < n; i++) PUSH(m, twice, mul(AT(f->mesh.at, i), 100.f));
#define FLOATS(name, l) {name, (l).p, (l).n, 1, 1, 'f', 4}
#define WAYS(name, l) {name, (l).p, (l).n, 1, 3, 'f', 4}
    const Has V = WAYS("v", f->mesh.at), F = {"f", tris.p, tris.n, 1, 3, 'u', 4}, L = FLOATS("length", length);
    const Has all[] = {V, F, L, FLOATS("density", share_), FLOATS("clump", share_), FLOATS("curl", share_), FLOATS("stiff", share_), FLOATS("under", share_), FLOATS("wide", wide_), FLOATS("lock", lock), WAYS("lie", lie), WAYS("root", color), WAYS("tip", color), FLOATS("wave", wave), FLOATS("fly", share_)};
    float lines[6][5][3];
    for (int i = 0; i < 6; i++) for (int k = 0; k < 5; k++) { const V3 p = AT(f->mesh.at, (size_t)i * 31); lines[i][k][0] = p.c[0] + 0.01f * (float)k; lines[i][k][1] = p.c[1]; lines[i][k][2] = p.c[2]; }
    const float six[6] = {3e-4f, 3e-4f, 3e-4f, 3e-4f, 3e-4f, 3e-4f};
    const Has drawn[] = {{"lines", lines, 6, 5, 3, 'f', 4}, {"wide", six, 6, 1, 1, 'f', 4}};
    const Bytes files[] = {arrays(m, all, 15), arrays(m, all, 3), arrays(m, drawn, 2)};
    for (int i = part; i < 3 && i == part; i++) {
        GroomOwn o;
        const char *why = NULL;
        if (!groom_own_is(files[i].p, files[i].n)) bad("it is hair of a maker's own");
        if (!groom_own_read(m, files[i].p, files[i].n, "coat", &o, &why)) bad(why);
        RGroomRecipe r = usual(m, "fur", 1.f);
        r.on = (RTextOpt){0};
        r.metres.c[0] = (RRealOpt){0};
        r.strands = (RU32Opt){true, 5000};
        r.tris = (RU32Opt){true, 3000};
        GroomWith mine = *with;
        mine.own = &o;
        one(f, h, &r, &mine, false, true);
        Groom *g = NULL;
        if (!groom_grow(m, &r, f, f, h, &mine, &g, &why)) bad(why);
        if (i == 2 ? g->roots.n != 6 : g->roots.n < 4000 || g->roots.n > 5200) bad("as many as were asked for");
        // Long hair falls into parts, short into none, and as wide as was said: every root of one lies no farther from its middle than that.
        if (i == 2 ? g->parts.n > 0 : !g->parts.n) bad("parts of long hair, and none of lines");
        for (size_t k = 0; k < g->roots.n; k++) {
            const GroomRoot *x = &AT(g->roots, k);
            if (x->part > g->parts.n || (x->part && len(sub(x->at, AT(g->parts, x->part - 1).at)) > (i ? 0.03f : 0.02f))) bad("a hair of a part that is not beside it");
            if (i < 2 && x->part && x->at.c[2] < 0.75f) bad("short hair in parts");
        }
        // Kept on the disk it is the same, waves and all; and an engine gets every hair, no wider than was said.
        shelved(g);
        const GroomBunch b = groom_bunch(m, g, with->threads);
        if (b.counts.n - b.guides != g->roots.n) bad("every hair that was asked for is written");
        for (size_t k = 0; i == 0 && k < b.wide.n; k++) if (AT(b.wide, k) > 9e-3f * 1.62f) bad("a hair wider than was said");      // the thickest of a coat is 1.61 of it
        // A hair that waves is as long as it was: at most what was said, with its luck; but for the few that grow in the hollow of the mouth, where flesh is all round them.
        size_t over = 0;
        for (size_t k = 0, at = 0; i == 0 && k < b.counts.n; at += AT(b.counts, k++)) {
            float long_ = 0.f;
            for (size_t q = 1; q < AT(b.counts, k); q++) long_ += len(sub(AT(b.at, at + q), AT(b.at, at + q - 1)));
            over += long_ > 4.5f;
        }
        if (over * 50 > b.counts.n) bad("a wave makes no hair longer");
        // So few triangles are told of, and what to do; its strips have their colour in their points where they are the coat's own.
        Grooms some = {0};
        PUSH(m, some, g);
        const GroomCards c = groom_cards(m, some, NULL, "M_Coat", 1., (Reals){0}, &(GroomCardsWith){NULL, NULL, with->threads, false});
        if (i == 2 ? c.notes.n > 0 : !c.notes.n || !strstr(c.notes.p[0], "triangles are few") || !strstr(c.notes.p[0], "tris=")) bad("what is said of strips too few");
        if ((json_get(json_get(json_get(&c.said, "extras"), "relay"), "tint")->kind == JSON_TRUE) != (i < 2)) bad("whose strips have colours in their points");
        // With its colours in its pictures no point has one.
        const GroomCards under[2] = {groom_cards(m, some, f, "M_Coat", 8., (Reals){0}, &(GroomCardsWith){NULL, NULL, with->threads, false}), groom_cards(m, some, f, "M_Coat", 8., (Reals){0}, &(GroomCardsWith){NULL, NULL, with->threads, true})};
        for (int k = 0; k < 2 && i == 1; k++) {
            const GroomPiece *p = &AT(under[k].lods, 0);
            size_t dyed = 0;
            for (size_t v = 0; v < p->tone.n; v++) for (int q = 0; q < 3; q++) dyed += fabsf(AT(p->tone, v).c[q] - 1.f) > 1e-6f;
            if (k ? dyed > 0 : !dyed) bad("where the colours of a coat are");
        }
        r.tris.v = 200000;
        // Where it is bare nothing grows.
        for (size_t k = 0; i < 2 && k < g->roots.n; k++) if (AT(g->roots, k).at.c[2] < 0.7f) bad("hair where there is none");
        if (i == 2) for (size_t k = 0; k < g->guides.n; k++) if (len(sub(AT(g->guides, k), v3(lines[k / 5][k % 5][0], lines[k / 5][k % 5][1], lines[k / 5][k % 5][2]))) > 1e-6f) bad("a line that is not where it was drawn");
    }
    const Has locks_ = {"locks", lines, 6, 5, 3, 'f', 4};
    if (part == 3) locked(m, f, &locks_, with);
    if (part == 4) swathed(m, f, with);
    if (part != 5) return;
    // ---- what is wrong
    GroomOwn o;
    const char *why = NULL;
    const Has far[] = {WAYS("v", twice), F, L};
    const Bytes off = arrays(m, far, 3);
    if (!groom_own_read(m, off.p, off.n, "coat", &o, &why)) bad(why);
    RGroomRecipe r = usual(m, "fur", 1.f);
    GroomWith mine = *with;
    mine.own = &o;
    Groom *g = NULL;
    if (groom_grow(m, &r, f, f, h, &mine, &g, &why) || !strstr(why, "does not lie on the figure")) bad("a skin elsewhere");
    Floats worse = {0};
    for (size_t i = 0; i < n; i++) PUSH(m, worse, i == 7 ? NAN : i == 9 ? 20.f : 0.01f);
    const Floats none = {(float[4]){0.f, 0.f, 0.f, 0.f}, 4, 4};
    Tris over = {0};
    PUSH(m, over, ((Tri){{0, 1, (uint32_t)n}}));
    const Has o_ver = {"f", over.p, 1, 1, 3, 'u', 4}, O[][4] = {{V, F, FLOATS("length", worse)}, {V, F, {"length", length.p, n - 1, 1, 1, 'f', 4}}, {V, F, L, FLOATS("lenght", share_)}, {V, o_ver, L}, {V, L}, {V, F, {"length", none.p, 4, 1, 1, 'f', 4}}, {V, F, L, drawn[0]}, {drawn[0], drawn[1], {"clump", six, 6, 1, 1, 'f', 4}}, {drawn[0], locks_}, {locks_, L}, {locks_, {"lie", lines, 6, 1, 3, 'f', 4}}};
    const struct { size_t n; const char *says; } SAYS[] = {{3, "`length` is nan at point 7 and wrong at 1 more"}, {3, "points: ("}, {4, "it has `lenght`"}, {3, "triangle 0 has the point"}, {2, "it has no `f`"}, {3, "points: ("}, {4, "`lines` and a skin"}, {3, "beside them go wide, root and tip alone"}, {2, "each in a call of its own"}, {2, "`locks` and a skin"}, {2, "it has `locks` and `lie`"}};
    for (size_t i = 0; i < sizeof SAYS / sizeof *SAYS; i++) { const Bytes b = arrays(m, O[i], SAYS[i].n); not_read(m, &b, SAYS[i].says); }
    // ---- a .glb: Y is up there, and what turns its mesh turns the way it lies
    for (int turned = 0; turned < 2; turned++) {
        const Bytes b = glb_of(m, "_LENGTH", turned);
        if (!groom_own_read(m, b.p, b.n, "coat", &o, &why)) bad(why);
        if (o.at.n != 3 || o.tris.n != 1 || fabsf(AT(o.length, 2) - 0.03f) > 1e-6f || len(sub(AT(o.lie, 0), turned ? v3(-1.f, 0.f, 0.f) : v3(0.f, 0.f, 1.f))) > 1e-4f) bad("the numbers of a .glb");
    }
    const Bytes b = glb_of(m, "_LONG", false);
    not_read(m, &b, "has `_LENGTH`");
}
/// Hair as people have it, on a plain ball: strips of the hairs there are and single ones; short, a hand long, bent back into itself, without a length, all from one place,
/// one, and more triangles than it can use. Within its triangles, each corner somewhere, alike on one thread and on many.
static void cropped(Mem *m, unsigned threads) {
    static const struct { size_t many, k, tris; float length; int odd; bool alone; } ASKS[] = {{6000, 6, 4000, 0.012f, 0, false}, {3000, 9, 9000, 0.2f, 0, false}, {2000, 4, 2000, 0.0017f, 0, true}, {800, 12, 40000, 0.05f, 0, true}, {900, 3, 300, 0.f, 0, false}, {900, 5, 900, 0.01f, 1, false}, {900, 5, 900, 0.01f, 2, false}, {3000, 9, 3000, 0.06f, 2, false}, {1, 2, 1, 0.001f, 0, true}, {1, 2, 0, 0.01f, 0, false}, {40, 2, 3, 0.01f, 0, false}};
    // As people's hair, and as fur.
    for (size_t i_ = 0; i_ < 2 * sizeof ASKS / sizeof *ASKS; i_++) {
        const size_t i = i_ / 2;
        const size_t many_ = SPOT(ASKS, i).many, k = SPOT(ASKS, i).k, tris = SPOT(ASKS, i).tris;
        GroomHairs h = {.n = k};
        for (size_t q = 0; q < many_; q++) {
            // The lower part has few: single ones there, beside strips.
            float up = 2.f * ((float)q + 0.5f) / (float)many_ - 1.f;
            up = up > -0.8f ? 0.5f * (up + 1.f) : up;
            const float a = 2.399963f * (float)q, r = sqrtf(mostf(1.f - up * up, 0.f));
            const V3 out = v3(r * cosf(a), r * sinf(a), up), side = unit(cross(out, v3(0.1f, 0.3f, 1.f))), root = SPOT(ASKS, i).odd == 1 ? v3(0.f, 0.f, 0.f) : mul(out, 0.1f);
            for (size_t e = 0; e < k; e++) {
                float t = (float)e / (float)(k - 1);
                if (SPOT(ASKS, i).odd == 2) t = t > 0.5f ? 1.f - t : t;
                PUSH(m, h.at, add(root, mul(add(mul(out, 0.4f * t), mul(side, t - 0.3f * t * t)), SPOT(ASKS, i).length)));
            }
            PUSH(m, h.up, out);
            PUSH(m, h.root, q % 3 ? v3(0.05f, 0.03f, 0.02f) : v3(0.4f, 0.4f, 0.4f));
            PUSH(m, h.tip, q % 3 ? v3(0.1f, 0.06f, 0.04f) : v3(0.5f, 0.5f, 0.5f));
            PUSH(m, h.wide, 7e-5f);
        }
        // One bent back into itself is a curl; one that only bows is none, nor is what is short.
        if ((groom_curls(&h) > 0.25f) != (SPOT(ASKS, i).odd == 2 && SPOT(ASKS, i).length > 0.03f)) bad("curls are not told from hair that only bends");
        GroomWefts w[2];
        for (unsigned t = 0; t < 2; t++) w[t] = groom_crop(m, &h, &(GroomWeftWith){.tris = tris, .seed = 5, .threads = t ? threads : 1, .fur = i_ % 2});
        if (w->tris.n > tris || (many_ > 1000 && !SPOT(ASKS, i).alone && w->tris.n * 4 < tris * 3)) bad("hair beyond its triangles, or far too little");
        if (SPOT(ASKS, i).alone && w->cards != many_) bad("hairs that are few enough do not each stand alone");
        if (w->uv.n != 3 * w->tris.n || w->n.n != w->uv.n || (w->tris.n && w->files.n < 3)) bad("hair without its pictures");
        for (size_t q = 0; q < w->uv.n; q++) if (!(len(AT(w->at, AT(w->tris, q / 3).v[q % 3])) < 0.15f + SPOT(ASKS, i).length) || !(fabsf(len(AT(w->n, q)) - 1.f) < 1e-3f) || !(AT(w->uv, q).c[0] >= 0.f && AT(w->uv, q).c[0] <= 1.f && AT(w->uv, q).c[1] >= 0.f && AT(w->uv, q).c[1] <= 1.f)) bad("a corner of hair is nowhere, looks nowhere, or lies outside its picture");
        bool alike = w[1].at.n == w->at.n && w[1].tris.n == w->tris.n && w[1].files.n == w->files.n && (!w->at.n || !memcmp(w[1].at.p, w->at.p, w->at.n * sizeof(V3))) && (!w->uv.n || !memcmp(w[1].uv.p, w->uv.p, w->uv.n * sizeof(V2)));
        for (size_t f = 0; alike && f < w->files.n; f++) alike = AT(w[1].files, f).png.n == AT(w->files, f).png.n && !memcmp(AT(w[1].files, f).png.p, AT(w->files, f).png.p, AT(w->files, f).png.n);
        if (!alike) bad("hair is not alike on one thread and on many");
    }
}
/// A hair has one way along itself, another than the next one's, and bends a little: its light is its own. One that says none lies level, and so does what is between them.
static void tilted(Mem *m) {
    for (int i = 0; i < 3; i++) {
        GroomSheet s = groom_sheet_new(m, 32, 32);
        const GroomInk ink = {.color = v3(.4f, .3f, .2f), .light = 1.f, .id = .5f, .rough = .46f, .tilt = i == 1 ? .4f : i ? -.4f : 0.f};
        groom_sheet_line(&s, (V2){{16.f, 0.f}}, (V2){{16.f, 32.f}}, 3.f, 1.f, &ink);
        groom_sheet_fill(&s);
        const GroomPics p = groom_sheet_pictures(m, &s, 1);
        Png seen = {0};
        Wrong w = {0};
        if (!png_rgba(m, AT(p, GROOM_NORMAL).png.p, AT(p, GROOM_NORMAL).png.n, &seen, &w)) bad(w.why);
        const int on = AT(seen.px, (16 * 32 + 16) * 4 + 1), off = AT(seen.px, (16 * 32 + 2) * 4 + 1);
        if (i == 0 ? on < 127 || on > 128 : i == 1 ? on < 165 : on > 90) bad("a hair does not lie along itself as it is said to");
        if (off < 126 || off > 129) bad("what is between hairs is turned as they are");
    }
    float least_ = 9.f, most_ = -9.f;
    for (uint32_t i = 0; i < 400; i++) { const float t = tilt_of(luck_of(3, i, 9), .5f, 1.f, .8f); least_ = leastf(least_, t); most_ = mostf(most_, t); }
    if (most_ > .49f || least_ < -.49f || most_ < .35f || least_ > -.35f) bad("hairs are turned along themselves too far, or all alike");
}
/// Wool under a short coat: over all that is dense, among its triangles, none where the coat runs out, on both sides of a thread the same; none on a body too large for its pictures.
static void woolled(Mem *m, unsigned threads) {
    enum { ROUND = 32, HIGH = 32 };
    for (int large = 0; large < 2; large++) {
        const float by = large ? 2.f : 0.1f;
        GroomOwn o = {0};
        GroomGround g = {0};
        for (int y = 0; y <= HIGH; y++) for (int x = 0; x < ROUND; x++) {
            const float a = 6.2831853f * (float)x / (float)ROUND, b = 3.1415927f * ((float)y * 0.98f + 0.3f) / (float)HIGH;
            const V3 out = v3(sinf(b) * cosf(a), sinf(b) * sinf(a), cosf(b));
            PUSH(m, o.at, mul(out, by));
            PUSH(m, g.up, out);
            PUSH(m, o.length, 0.012f);
            PUSH(m, o.lie, v3(0.f, 0.f, -1.f));
        }
        for (uint32_t y = 0; y < HIGH; y++) for (uint32_t x = 0; x < ROUND; x++) {
            const uint32_t p = y * ROUND + x, q = y * ROUND + (x + 1) % ROUND;
            PUSH(m, o.tris, ((Tri){{p, p + ROUND, q + ROUND}}));
            PUSH(m, o.tris, ((Tri){{p, q + ROUND, q}}));
            for (int k = 0; k < 2; k++) PUSH(m, g.much, y < HIGH / 2 ? 1.f : 0.f);
        }
        g.on = mesh_of_tris(m, o.at, o.tris);
        const GroomHairs h = groom_fleece(m, &o, &(GroomFleeceWith){.strands = 20000, .seed = 5, .vary = 0.25f, .color = v3(0.2f, 0.15f, 0.1f), .threads = threads, .tris = 12000});
        GroomWefts w[2];
        for (unsigned k = 0; k < 2; k++) w[k] = groom_crop(m, &h, &(GroomWeftWith){.tris = 12000, .seed = 5, .threads = k ? threads : 1, .skin = &g.on, .wool = &g, .coat = true});
        size_t wool = 0, low = 0;
        for (size_t t = 0; t < w->tris.n; t++) {
            bool on = true;
            for (int q = 0; q < 3; q++) on &= fabsf(len(AT(w->at, AT(w->tris, t).v[q])) / by - 1.f) < 1e-6f;
            wool += on;
            low += on && AT(w->at, AT(w->tris, t).v[0]).c[2] < -0.15f * by;
        }
        if (w->tris.n > 12000) bad("a coat with wool beyond its triangles");
        if (large ? wool > 0 : wool != ROUND * HIGH) bad("wool is not over all that is dense, or is on a body too large for it");
        if (low) bad("wool where the coat has run out");
        for (size_t q = 0; q < w->uv.n; q++) for (int c = 0; c < 2; c++) if (!(AT(w->uv, q).c[c] >= 0.f && AT(w->uv, q).c[c] <= 1.f)) bad("wool beside its picture");
        bool alike = w[1].at.n == w->at.n && w[1].files.n == w->files.n && !memcmp(w[1].at.p, w->at.p, w->at.n * sizeof(V3)) && !memcmp(w[1].uv.p, w->uv.p, w->uv.n * sizeof(V2));
        for (size_t f = 0; alike && f < w->files.n; f++) alike = AT(w[1].files, f).png.n == AT(w->files, f).png.n && !memcmp(AT(w[1].files, f).png.p, AT(w->files, f).png.p, AT(w->files, f).png.n);
        if (!alike) bad("wool is not alike on one thread and on many");
    }
}
/// A coat that ends half way round a ball thins out there and nowhere else: shorter, sparser and finer the nearer to the end, the bare side with the hue of the hair beside it. 0: as it was.
static void edged(Mem *m) {
    enum { ROUND = 96, HIGH = 96 };
    GroomOwn o = {0};
    for (int y = 0; y <= HIGH; y++) for (int x = 0; x <= ROUND; x++) {      // cut along one side, as a skin is by its pictures
        const float a = 6.2831853f * (float)(x % ROUND) / (float)ROUND, b = 3.1415927f * (float)y / (float)HIGH;
        PUSH(m, o.at, mul(v3(sinf(b) * cosf(a), sinf(b) * sinf(a), cosf(b)), 0.1f));
        const bool hair = y < HIGH / 2;
        PUSH(m, o.length, hair ? 0.01f : 0.f);
        PUSH(m, o.tip, hair ? v3(0.5f, 0.4f, 0.3f) : v3(0.f, 0.f, 0.f));
    }
    for (uint32_t y = 0; y < HIGH; y++) for (uint32_t x = 0; x < ROUND; x++) {
        const uint32_t p = y * (ROUND + 1) + x, q = p + ROUND + 1;
        PUSH(m, o.tris, ((Tri){{p, q, q + 1}}));
        PUSH(m, o.tris, ((Tri){{p, q + 1, p + 1}}));
    }
    static const float OVER[] = {0.f, -1.f, 0.03f};
    for (int way = 0; way < 3; way++) {
        GroomOwn is = o;
        is.length = (Floats){0}; is.tip = (V3s){0};
        for (size_t v = 0; v < o.at.n; v++) { PUSH(m, is.length, AT(o.length, v)); PUSH(m, is.tip, AT(o.tip, v)); }
        GroomEdge e;
        groom_edge(m, &is, SPOT(OVER, way), 3, &e);
        if (e.in.n != o.at.n || e.over.n != o.at.n || e.like.n != o.at.n || (!way) != !is.fade.n) bad("an end without its numbers");
        double near_ = 0., deep = 0.;
        size_t nears = 0, deeps = 0;
        for (size_t v = 0; v < o.at.n; v++) {
            const float round = 0.1f * (1.5707963f - acosf(withinf(AT(o.at, v).c[2] * 10.f, -1.f, 1.f)));
            if (fabsf(round) < 0.05f && fabsf(AT(e.in, v) - round) > 0.006f) bad("how far in a point is");
            if (AT(o.length, v) <= 0.f) { if (AT(is.length, v) > 0.f) bad("hair where none was said"); if (way && fabsf(round) < 0.05f && !(AT(is.tip, v).c[0] > 0.49f)) bad("bare skin at the end with a hue of its own"); continue; }
            if (AT(is.length, v) > AT(o.length, v) || (!way && AT(is.length, v) < 0.01f)) bad("hair longer than was said, or shorter with no edge");
            if (round < 0.006f) { near_ += (double)AT(is.length, v); nears++; }
            if (round > 0.06f) { deep += (double)AT(is.length, v); deeps++; }
        }
        near_ /= (double)nears; deep /= (double)deeps;
        if (deep < 0.00999 || (way && near_ > 0.5 * deep)) bad("a coat that does not thin out where it ends, or does where it does not");
    }
}
/// Where a skin's triangles make steps of the line a coat ends on, its hair runs out along a smoother one: what stands out of it is shorter than what lies as far in on a straight one, and none grows on bare points.
static void stepped(Mem *m) {
    enum { SIDE = 80, TOOTH = 3 };
    double out_[2] = {0., 0.};
    for (int steps = 0; steps < 2; steps++) {
        GroomOwn o = {0};
        Floats was = {0};
        for (int y = 0; y <= SIDE; y++) for (int x = 0; x <= SIDE; x++) {
            PUSH(m, o.at, v3(0.002f * (float)x, 0.002f * (float)y, 0.f));
            const bool hair = y >= 30 + (steps && x / TOOTH % 2 ? 2 * TOOTH : 0);
            PUSH(m, o.length, hair ? 0.012f : 0.f);
            PUSH(m, was, hair ? 1.f : 0.f);
        }
        for (uint32_t y = 0; y < SIDE; y++) for (uint32_t x = 0; x < SIDE; x++) { const uint32_t p = y * (SIDE + 1) + x, q = p + SIDE + 1; PUSH(m, o.tris, ((Tri){{p, p + 1, q + 1}})); PUSH(m, o.tris, ((Tri){{p, q + 1, q}})); }
        GroomEdge e;
        groom_edge(m, &o, -1.f, 3, &e);
        size_t n = 0;
        for (size_t v = 0; v < was.n; v++) {
            if (AT(was, v) <= 0.f && AT(o.length, v) > 0.f) bad("hair in the notch of a stepped end");
            const size_t x = v % (SIDE + 1), y = v / (SIDE + 1);
            if (y >= 31 && y < 34 && x % (2 * TOOTH) == 1 && x > 12 && x < SIDE - 12) { SPOT(out_, steps) += (double)AT(e.in, v); n++; }
        }
        SPOT(out_, steps) /= (double)n;
    }
    if (!(out_[1] < 0.6 * out_[0])) bad("a coat's end keeps the steps of its skin's triangles");
}
/// A hair is as thick whichever way it crosses its picture, also where that has fewer pixels along than across; and only a short coat is let go of its locks where it ends: a longer one lies as a net, also if short tufts stand before it on the bare skin.
static void unwebbed(Mem *m) {
    static const V2 WAYS[] = {{{0.f, 50.f}}, {{20.f, 40.f}}, {{60.f, 40.f}}, {{120.f, 5.f}}};
    const V2 pixel = {{0.00009f, 0.00036f}};
    for (size_t i = 0; i < sizeof WAYS / sizeof *WAYS; i++) {
        GroomSheet s = groom_sheet_new(m, 160, 80);
        const V2 a = {{12.f, 12.f}}, b = {{12.f + SPOT(WAYS, i).c[0], 12.f + SPOT(WAYS, i).c[1]}};
        groom_sheet_line(&s, a, b, 4.f * groom_sheet_aslant(a, b, pixel), 1.f, &(GroomInk){.color = v3(1.f, 1.f, 1.f)});
        double on = 0.;
        for (size_t p = 0; p < s.there.n; p++) on += (double)AT(s.there, p) * (double)(pixel.c[0] * pixel.c[1]);
        const double wide = on / hypot((double)(SPOT(WAYS, i).c[0] * pixel.c[0]), (double)(SPOT(WAYS, i).c[1] * pixel.c[1]));
        if (fabs(wide / (double)(8.f * pixel.c[0]) - 1.) > 0.06) bad("a hair is thicker the more it crosses its picture");
    }
    for (int long_ = 0; long_ < 2; long_++) {
        enum { SIDE = 60 };
        GroomOwn o = {0};
        for (int y = 0; y <= SIDE; y++) for (int x = 0; x <= SIDE; x++) { PUSH(m, o.at, v3(0.002f * (float)x, 0.002f * (float)y, 0.f)); PUSH(m, o.length, y < 20 ? 0.f : !long_ ? 0.012f : y < 28 ? 0.009f : y == 28 ? 0.f : 0.06f); }
        for (uint32_t y = 0; y < SIDE; y++) for (uint32_t x = 0; x < SIDE; x++) { const uint32_t p = y * (SIDE + 1) + x, q = p + SIDE + 1; PUSH(m, o.tris, ((Tri){{p, p + 1, q + 1}})); PUSH(m, o.tris, ((Tri){{p, q + 1, q}})); }
        GroomEdge e;
        groom_edge(m, &o, -1.f, 3, &e);
        float fine = 0.f;
        for (size_t v = 0; v < o.fine.n; v++) fine = mostf(fine, AT(o.fine, v));
        if (long_ ? fine > 0.01f : fine < 0.99f) bad("a long coat with short tufts before it is let go of its locks where it ends, or a short one is not");
    }
}
/// A coat of single hairs by numbers on a plain ball, and the cards made of them: rings, waves, silk, hair a hand long, bare places, triangles without a size;
/// few, thin and many. As many hairs as were asked for, each from its skin, no longer than was said; alike on one thread and on many.
static void fleeced(Mem *m, unsigned threads) {
    enum { ROUND = 48, HIGH = 24 };
    V3s at = {0};
    Tris tris = {0};
    for (int y = 0; y <= HIGH; y++) for (int x = 0; x < ROUND; x++) { const float a = 6.2831853f * (float)x / (float)ROUND, b = 3.1415927f * (float)y / (float)HIGH; PUSH(m, at, mul(v3(sinf(b) * cosf(a), sinf(b) * sinf(a), cosf(b)), 0.1f)); }
    for (uint32_t y = 0; y < HIGH; y++) for (uint32_t x = 0; x < ROUND; x++) {
        const uint32_t p = y * ROUND + x, q = y * ROUND + (x + 1) % ROUND;
        PUSH(m, tris, ((Tri){{p, p + ROUND, q + ROUND}}));
        PUSH(m, tris, ((Tri){{p, q + ROUND, q}}));
    }
    const Mesh skin = mesh_of_tris(m, at, tris);
    static const struct { float length, curl, clump, wide, bare; size_t strands, tris; bool thin; } ASKS[] = {{0.025f, 1.f, 0.9f, 0.f, -1.f, 20000, 9000, false}, {0.02f, 0.4f, 0.7f, 0.f, 0.02f, 20000, 9000, false}, {0.006f, 0.f, 0.45f, 0.f, -1.f, 60000, 200, false}, {0.2f, 0.7f, 0.5f, 0.f, 0.05f, 3000, 9000, false}, {0.01f, 0.f, 0.f, 5e-5f, -1.f, 2000, 3000, true}, {0.01f, 0.5f, 1.f, 0.f, -1.f, 1, 1, true}, {0.01f, 1.f, 1.f, 0.f, -1.f, 700, 0, true}};
    for (size_t i = 0; i < sizeof ASKS / sizeof *ASKS; i++) {
        const float bare = SPOT(ASKS, i).bare, most_ = SPOT(ASKS, i).length;
        Floats length = {0}, curl = {0}, clump = {0}, wide = {0};
        V3s color = {0};
        for (size_t v = 0; v < at.n; v++) {
            PUSH(m, length, AT(at, v).c[2] < bare ? 0.f : most_);
            PUSH(m, curl, SPOT(ASKS, i).curl);
            PUSH(m, clump, SPOT(ASKS, i).clump);
            PUSH(m, wide, SPOT(ASKS, i).wide);
            PUSH(m, color, AT(at, v).c[0] > 0.f ? v3(0.6f, 0.5f, 0.4f) : v3(0.1f, 0.05f, 0.02f));
        }
        const Has all[] = {WAYS("v", at), {"f", tris.p, tris.n, 1, 3, 'u', 4}, FLOATS("length", length), FLOATS("curl", curl), FLOATS("clump", clump), WAYS("root", color), FLOATS("wide", wide)};
        const Bytes file = arrays(m, all, SPOT(ASKS, i).wide > 0.f ? 7 : 6);
        GroomOwn o;
        const char *why = NULL;
        if (!groom_own_read(m, file.p, file.n, "coat", &o, &why)) bad(why);
        GroomHairs h[2];
        GroomWefts w[2];
        for (unsigned k = 0; k < 2; k++) {
            h[k] = groom_fleece(m, &o, &(GroomFleeceWith){.strands = SPOT(ASKS, i).strands, .seed = 5, .vary = 0.25f, .color = v3(0.2f, 0.2f, 0.2f), .threads = k ? threads : 1});
            w[k] = groom_weft(m, &h[k], &skin, &(GroomWeftWith){.tris = SPOT(ASKS, i).tris, .seed = 5, .under = i % 2 ? NULL : &skin, .threads = k ? threads : 1});
        }
        const size_t many_ = h->wide.n, k = h->n;
        if (many_ != SPOT(ASKS, i).strands || h->at.n != many_ * k || h->root.n != many_) bad("not the hairs of a coat that were asked for");
        if ((h->bare > 0.12f) != SPOT(ASKS, i).thin) bad("skin seen between hairs is not said, or is where there is none");;
        for (size_t q = 0; q < h->at.n; q++) if (!isfinite(len(AT(h->at, q))) || len(AT(h->at, q)) > 0.102f + 1.7f * most_) bad("a hair of a coat that is nowhere, or longer than was said");
        for (size_t q = 0; q < many_; q++) if (fabsf(len(AT(h->at, q * k)) - 0.1f) > 0.003f || AT(h->at, q * k).c[2] < bare - 0.014f) bad("a hair that does not grow from its skin, or where it is bare");
        if (w->tris.n > SPOT(ASKS, i).tris || (many_ > 10000 && SPOT(ASKS, i).tris > 1000 && w->tris.n * 2 < SPOT(ASKS, i).tris)) bad("cards beyond their triangles, or far too few");
        for (size_t q = 0; q < w->uv.n; q++) if (!isfinite(len(AT(w->at, AT(w->tris, q / 3).v[q % 3]))) || !(fabsf(len(AT(w->n, q)) - 1.f) < 1e-3f) || !(AT(w->uv, q).c[0] >= 0.f && AT(w->uv, q).c[0] <= 1.f && AT(w->uv, q).c[1] >= 0.f && AT(w->uv, q).c[1] <= 1.f)) bad("a corner of a card is nowhere, looks nowhere, or lies outside its picture");
        if (h[1].at.n != h->at.n || (h->at.n && memcmp(h[1].at.p, h->at.p, h->at.n * sizeof(V3))) || h[1].bare != h->bare || h[1].wants != h->wants || w[1].at.n != w->at.n || (w->at.n && memcmp(w[1].at.p, w->at.p, w->at.n * sizeof(V3))) || w[1].asks != w->asks) bad("a coat is not alike on one thread and on many");
        // Drawn by somebody else, the same hairs know the way out by the skin.
        GroomHairs g = {.n = k, .at = h->at, .root = h->root, .tip = h->tip, .wide = h->wide};
        if (many_) groom_ways_out(m, &g, &skin, threads);
        for (size_t q = 0; q < g.up.n; q++) if (dot(AT(g.up, q), unit(AT(g.at, q * k))) < 0.9f) bad("a hair that does not know the way out");
        TOLD(h->at);
        TOLD(w->at);
    }
    printf("%016llx\n", (unsigned long long)sum);
}
/// Hair shorter than its lock is said to be wide lies the way it is to lie, and does not lean to the middle of each lock: a star, with skin round it.
static void short_in_locks(Mem *m, unsigned threads) {
    enum { SIDE = 24 };
    GroomOwn o = {0};
    for (uint32_t y = 0; y <= SIDE; y++) for (uint32_t x = 0; x <= SIDE; x++) { PUSH(m, o.at, v3(0.01f * (float)x, 0.01f * (float)y, 0.f)); PUSH(m, o.length, 0.012f); PUSH(m, o.lie, v3(1.f, 0.f, 0.f)); PUSH(m, o.lock, 0.045f); PUSH(m, o.clump, 0.6f); }
    for (uint32_t y = 0; y < SIDE; y++) for (uint32_t x = 0; x < SIDE; x++) { const uint32_t p = y * (SIDE + 1) + x, q = p + SIDE + 1; PUSH(m, o.tris, ((Tri){{p, p + 1, q + 1}})); PUSH(m, o.tris, ((Tri){{p, q + 1, q}})); }
    const GroomHairs h = groom_fleece(m, &o, &(GroomFleeceWith){.strands = 6000, .seed = 5, .vary = 0.25f, .color = v3(0.2f, 0.2f, 0.2f), .threads = threads, .tris = 12000});
    size_t astray = 0;
    for (size_t i = 0; i < h.wide.n; i++) { const V3 d = sub(AT(h.at, (i + 1) * h.n - 1), AT(h.at, i * h.n)); astray += d.c[0] < 0.7f * len(v3(d.c[0], d.c[1], 0.f)); }
    if (!h.wide.n || astray * 10 > h.wide.n) { fprintf(stderr, "%zu of %zu\n", astray, h.wide.n); bad("short hair leans to the middle of its lock, and not the way it lies"); }
}
/// A mane a span long on a ball: its strips go by its locks, are never more than they may be, are alike on one thread and on many, and no line of one turns by a corner.
static void maned(Mem *m, unsigned threads) {
    enum { ROUND = 48, HIGH = 24 };
    GroomOwn o = {0};
    for (int y = 0; y <= HIGH; y++) for (int x = 0; x < ROUND; x++) {
        const float a = 6.2831853f * (float)x / (float)ROUND, b = 3.1415927f * (float)y / (float)HIGH;
        PUSH(m, o.at, mul(v3(sinf(b) * cosf(a), sinf(b) * sinf(a), cosf(b)), 0.2f));
        PUSH(m, o.length, y < HIGH / 2 ? 0.15f : 0.02f);
        PUSH(m, o.lie, unit(v3(cosf(a), sinf(a), -1.f)));
        PUSH(m, o.lock, 0.01f);
        PUSH(m, o.curl, 0.3f);
    }
    for (uint32_t y = 0; y < HIGH; y++) for (uint32_t x = 0; x < ROUND; x++) {
        const uint32_t p = y * ROUND + x, q = y * ROUND + (x + 1) % ROUND;
        PUSH(m, o.tris, ((Tri){{p, p + ROUND, q + ROUND}}));
        PUSH(m, o.tris, ((Tri){{p, q + ROUND, q}}));
    }
    const Mesh ball = mesh_of_tris(m, o.at, o.tris);
    static const size_t TRIS[] = {0, 40, 3000, 12000};
    for (int i = 0; i < 4; i++) {
        GroomHairs h[2];
        GroomWefts w[2];
        for (unsigned k = 0; k < 2; k++) {
            h[k] = groom_fleece(m, &o, &(GroomFleeceWith){.strands = 6000, .seed = 5, .vary = 0.25f, .color = v3(0.2f, 0.2f, 0.2f), .threads = k ? threads : 1, .tris = SPOT(TRIS, i)});
            w[k] = groom_crop(m, &h[k], &(GroomWeftWith){.tris = SPOT(TRIS, i), .seed = 5, .threads = k ? threads : 1, .skin = &ball});
        }
        // No strip lies in the round skin with a side of it. Of those of 12,000 triangles not put out of it 700 corners did.
        size_t in = 0;
        for (size_t q = 0; i == 3 && q < w->at.n; q++) in += len(AT(w->at, q)) < 0.1965f;
        if (in) bad("strips of a mane that lie in the skin they grow on");
        size_t wool = 0;
        for (size_t q = 0; q < h->ask.n; q++) wool += AT(h->ask, q) > 1.5f;
        if (!wool || wool * 2 > h->wide.n) bad("a mane with no wool under it, or of nothing else");
        if (w->tris.n > SPOT(TRIS, i) || (i > 1 && w->tris.n * 10 < SPOT(TRIS, i) * 8)) bad("strips of a mane beyond their triangles, or far too few");
        if (w[1].at.n != w->at.n || (w->at.n && memcmp(w[1].at.p, w->at.p, w->at.n * sizeof(V3)))) bad("a mane is not alike on one thread and on many");
        if (i > 1 && !(h->got > 1.5f * h->said && h->got < 0.2f)) bad("locks too narrow for their triangles, and nothing of it said");
        if (!i && h->got > 0.f) bad("locks as wide as they were said, and something said of it");
        for (size_t q = 0; q < w->at.n; q++) if (!isfinite(len(AT(w->at, q))) || len(AT(w->at, q)) > 0.45f) bad("a strip of a mane that is nowhere");
        size_t held = 0;
        for (size_t q = 0; q < h->lock.n; q++) held += AT(h->lock, q) != UINT32_MAX;
        if (!held || held == h->lock.n) bad("a mane without locks, or stubble with them");
    }
    // Skin between the hairs is told where a full coat was asked for, and not where it is let run out, nor of hairs finer than a pixel of their strips.
    static const struct { size_t strands; float wide; bool real, out; } COATS[] = {{20000, 6e-5f, false, false}, {150000, 6e-5f, false, false}, {150000, 6e-5f, true, false}, {150000, 6e-5f, false, true}};
    static const bool TOLD_[] = {true, false, true, false};
    for (int i = 0; i < 4; i++) {
        GroomOwn c = {.at = o.at, .tris = o.tris};
        for (size_t v = 0; v < o.at.n; v++) { PUSH(m, c.length, SPOT(COATS, i).out ? 0.05f * withinf(AT(o.at, v).c[2] * 2.5f + 0.5f, 0.f, 1.f) : 0.03f); PUSH(m, c.wide, SPOT(COATS, i).wide); }
        const GroomHairs h = groom_fleece(m, &c, &(GroomFleeceWith){.strands = SPOT(COATS, i).strands, .seed = 5, .vary = 0.25f, .color = v3(0.2f, 0.2f, 0.2f), .threads = 1, .tris = 9000, .real = SPOT(COATS, i).real});
        if ((h.bare > 0.12f) != SPOT(TOLD_, i)) bad("skin between hairs is told where there is none, or is not where there is");
    }
    V3 line[6] = {{{0.f, 0.f, 0.f}}, {{0.02f, 0.f, 0.f}}, {{0.02f, 0.02f, 0.f}}, {{0.04f, 0.02f, 0.f}}, {{0.04f, 0.04f, 0.f}}, {{0.06f, 0.04f, 0.f}}};
    groom_rounder(line, 6, 0.22f);
    for (int k = 1; k < 5; k++) if (dot(unit(sub(line[k], line[k - 1])), unit(sub(line[k + 1], line[k]))) < 0.97f) bad("a line that still has a corner");
}
int main(int n, char **a) {
    if (n < 4) return 1;
    const unsigned threads = (unsigned)atoi(a[2]);
    const int part = atoi(a[3]);
    Mem mem, *m = &mem;
    mem_open(m);
    if (!strcmp(a[1], "fleece")) {
        if (!part) { edged(m); tilted(m); stepped(m); unwebbed(m); woolled(m, threads); fleeced(m, threads); } else { maned(m, threads); short_in_locks(m, threads); cropped(m, threads); }
        mem_close(m);
        return 0;
    }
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
    if (!strcmp(a[1], "own")) own(m, f, &h, &with, part);
    else if (!strcmp(a[1], "odd")) odd(m, f, &h, &with, part);
    else for (int i = part; i < 30; i += 6) { const RGroomRecipe r = usual(m, i < 22 ? groom_HAIR[i] : groom_OTHER[i - 22], 0.03f);            /* a mane is a beast's */ one(f, &h, &r, &with, i == 29, i / 6 % 3 == part % 3); }
    printf("%zu made of %zu strands, %zu refused, %016llx\n", made, strands, refused, (unsigned long long)sum);
    mem_close(m);
    return 0;
}
