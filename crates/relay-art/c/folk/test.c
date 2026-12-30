// Crowds by themselves, with no Rust round them, for the checkers:
//   test who <seeds>      who is who, of every ready set and of one said in full: nobody twice, no two things together that may not be, only what is for
//                         his kind, as many of each kind as was said; the same again from the same seed, others from another
//   test bad 1            what is said wrong is refused in words that name it
//   test spoilt <n>       n of those recipes with a letter or a number spoilt: read, or refused with a reason
//   test made <threads>   two people made whole, on one thread and on many: the same to the byte; one skeleton, one set of pictures, four levels, each
//                         sparser than the last, and no weight or place that is none
//   test look <which>     the same two in one of the looks: his colours in his points or on the palette, one set of pictures for both, on one thread and on many
//   test steps 1          a foot that rolls over heel and ball stays where it stands on whoever takes the walk over: other legs, a shoe, shorter steps
// run: who 1
// run: bad 1
// run: spoilt 40
// run: steps 1
// run: made 3
// run: look 0
// run: look 1
// run: look 5
// run: look 6
// threads: made 3
// threads: look 6
#include <stdio.h>
#include <stdlib.h>
#include "call/call.h"
#include "folk/folk.h"
#include "make/make.h"
#include "folk/in.h"

#define COUNT(a) (sizeof (a) / sizeof *(a))
#define SAY(...) do { printf(__VA_ARGS__); exit(1); } while (0)
static uint64_t hashed(uint64_t h, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; return h; }
static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static bool same(Text a, Text b) { return a.n == b.n && (!a.n || !memcmp(a.p, b.p, a.n)); }
static bool reads(MakeTool *t, Mem *m, const char *text, CallStore *said, CallWrong *wrong) { StarRules rules = star_rules(); return call_eval(m, &rules, text, strlen(text), make_helped(t), said, wrong); }

// ---- who is who
static uint64_t look_of(const FolkPerson *x) {
    uint64_t h = 14695981039346656037u; const RHumanRecipe *w = x->who; const double body[5] = {w->height, w->masc, w->muscle, w->weight, w->age};
    h = hashed(h, body, sizeof body); h = hashed(h, &x->skin, sizeof x->skin); h = hashed(h, &x->tone, sizeof x->tone); h = hashed(h, &x->hair, sizeof x->hair); h = hashed(h, x->gait.p, x->gait.n);
    for (size_t i = 0; i < x->on.n; i++) { h = hashed(h, &x->on.p[i].piece, 4); h = hashed(h, x->on.p[i].tints.p, x->on.p[i].tints.n * sizeof(D3)); }
    return h;
}
static bool has(const FolkSaid *o, const FolkPerson *x, Text t) {
    const FolkKind *k = &o->kinds.p[x->kind];
    if (same(k->name, t) || same(k->like, t)) return true;
    for (size_t i = 0; i < x->on.n; i++) if (same(o->pieces.p[x->on.p[i].piece].name, t)) return true;
    return false;
}
static uint64_t whole_crowd(MakeTool *t, const char *text, size_t *many) {
    Mem m; CallStore said; CallWrong wrong = {0}; const FolkPerson *one = NULL; uint64_t h = 1;
    mem_open(&m);
    if (!reads(t, &m, text, &said, &wrong)) SAY("%s\n  %u: %.*s\n", text, wrong.at.line, (int)wrong.message.n, wrong.message.p);
    const RFigureRecipes *all = &said.recipe.figures; const FolkSaid *o = all->n ? folk_of(&all->p[0], &one) : NULL;
    if (!o || o->people.n != all->n || one != o->people.p) SAY("%s\n  is no crowd of all its people\n", text);
    // All they are is on one sheet: an eye with a picture of its own is a white ball on it.
    for (size_t i = 0; i < o->pieces.n; i++) { const RFigureRecipe *on = o->pieces.p[i].on; for (size_t k = 0; on && on->texture && k < on->texture->sets.n; k++) if (on->texture->sets.p[k].keep) SAY("%s\n  %.*s has a picture of its own\n", text, (int)o->pieces.p[i].name.n, o->pieces.p[i].name.p); }
    Reals shares = {0}; double whole = 0.; struct { uint64_t *p; size_t n, cap; } looks = {0};
    SIZED(&m, shares, o->kinds.n); FILL(shares, 0.);
    for (size_t i = 0; i < o->people.n; i++) {
        const FolkPerson *x = &o->people.p[i];
        shares.p[x->kind]++;
        PUSH(&m, looks, look_of(x));
        for (size_t k = 0; k < i; k++) if (looks.p[k] == looks.p[i]) SAY("%s\n  %zu and %zu are one\n", text, k + 1, i + 1);
        for (size_t k = 0; k < x->on.n; k++) {
            const FolkPiece *p = &o->pieces.p[x->on.p[k].piece]; bool is = !p->who.n;
            for (size_t q = 0; q < p->who.n; q++) is |= same(o->kinds.p[x->kind].name, p->who.p[q]) || same(o->kinds.p[x->kind].like, p->who.p[q]);
            if (!is) SAY("%s\n  %zu, a %.*s, wears %.*s\n", text, i + 1, (int)o->kinds.p[x->kind].name.n, o->kinds.p[x->kind].name.p, (int)p->name.n, p->name.p);
            if (x->on.p[k].tints.n != p->tints.n && p->is == FOLK_WEAR) SAY("%.*s has %zu dyes and got %zu\n", (int)p->name.n, p->name.p, p->tints.n, x->on.p[k].tints.n);
        }
        for (size_t k = 0; k < o->never.n; k++) { const RTexts *n = &o->never.p[k]; bool all_ = true; for (size_t q = 0; q < n->n; q++) all_ &= has(o, x, n->p[q]); if (all_) SAY("%s\n  %zu has %.*s with %.*s\n", text, i + 1, (int)n->p[0].n, n->p[0].p, (int)n->p[1].n, n->p[1].p); }
        h = hashed(h, &looks.p[i], 8);
    }
    // Whoever is the only one of his kind has something else to put on too, and nothing is made for that alone.
    for (size_t k = 0; k < o->kinds.n; k++) {
        size_t had = 0;
        for (size_t i = 0; i < o->spare.n; i++) {
            const FolkPerson *x = &o->spare.p[i];
            if (x->kind != k) continue;
            had++;
            for (size_t q = 0; q < x->on.n; q++) {
                const uint32_t piece = x->on.p[q].piece; const FolkPiece *p = &o->pieces.p[piece]; bool is = !p->who.n, worn = false;
                for (size_t w = 0; w < p->who.n; w++) is |= same(o->kinds.p[k].name, p->who.p[w]) || same(o->kinds.p[k].like, p->who.p[w]);
                for (size_t w = 0; w < o->people.n && !worn; w++) for (size_t z = 0; z < o->people.p[w].on.n; z++) worn |= o->people.p[w].on.p[z].piece == piece;
                if (!is || !worn) SAY("%s\n  spare for a %.*s: %.*s, which %s\n", text, (int)o->kinds.p[k].name.n, o->kinds.p[k].name.p, (int)p->name.n, p->name.p, is ? "nobody wears" : "he may not wear");
            }
        }
        if (shares.p[k] > 0. && !had) SAY("%s\n  nothing spare for a %.*s\n", text, (int)o->kinds.p[k].name.n, o->kinds.p[k].name.p);
    }
    for (size_t k = 0; k < o->kinds.n; k++) whole += o->kinds.p[k].share;
    for (size_t k = 0; k < o->kinds.n; k++) { const double want = o->kinds.p[k].share / whole * (double)o->people.n; if (fabs(want - shares.p[k]) > 1.5) SAY("%s\n  %g of %.*s, not %g\n", text, shares.p[k], (int)o->kinds.p[k].name.n, o->kinds.p[k].name.p, want); }
    *many += o->people.n;
    mem_close(&m);
    return h;
}
#define OWN "def w(kind, mat, **k):\n    def dress(f):\n        f.add(cloth.wear(kind, on=f, tris=600, **k), mat, swing=False)\n        f.texture({mat: tex.like(\"wool\", color=\"#d9d4ca\")}, size=256)\n    return dress\n"
static const char *const CROWDS[] = {"folk.crowd(\"A\", %u, wear=\"village\", seed=%u)\n", "folk.crowd(\"A\", %u, wear=\"city\", seed=%u)\n", "folk.crowd(\"A\", %u, wear=\"army\", seed=%u)\n",
    OWN "smith = folk.kind(\"smith\", like=\"man\", share=3, muscle=(.7, 1), age=(28, 60), gait=[\"heavy\"])\n"
        "folk.crowd(\"A\", %u, seed=%u, who=[smith, folk.kind(\"woman\")], people=[\"african\", \"asian\"], wear=[\"village\", (\"over\", [1, folk.piece(\"smith's vest\", w(\"vest\", \"Wool\"), colors=[\"#5a3a2a\", \"#2f3a44\"], who=[\"smith\"]), \"bare\"])], never=[(\"bare\", \"rolled shirt\")])\n"};
static int who(unsigned seeds) {
    MakeTool *t = make_open(&(MakeSet){.threads = 1}); size_t many = 0; static char text[2048];
    for (size_t i = 0; i < COUNT(CROWDS); i++) for (unsigned s = 1; s <= seeds; s++) {
        snprintf(text, sizeof text, CROWDS[i], s == 1 ? 200u : 20u + s, s); const uint64_t a = whole_crowd(t, text, &many);
        if (whole_crowd(t, text, &many) != a) SAY("%s  the same seed gives others\n", text);
        snprintf(text, sizeof text, CROWDS[i], s == 1 ? 200u : 20u + s, s + 100);
        if (whole_crowd(t, text, &many) == a) SAY("%s  another seed gives the same\n", text);
    }
    make_close(t);
    printf("%zu people, nobody twice, nothing worn that may not be\n", many);
    return 0;
}

// ---- what is said wrong
static const char *const BAD[][2] = {
    {"folk.crowd()", "name"}, {"folk.crowd(\"a/b\")", "a/b"}, {"folk.crowd(\"A\", 501)", "500"}, {"folk.crowd(\"A\", 0)", "many"}, {"folk.crowd(\"A\", wear=\"vilage\")", "vilage"}, {"folk.crowd(\"A\", tris=100)", "tris"},
    {"folk.crowd(\"A\", size=1000)", "size"}, {"folk.crowd(\"A\", who={\"mann\": 2})", "did you mean"}, {"folk.crowd(\"A\", who={\"man\": -1})", "share"}, {"folk.crowd(\"A\", who={\"man\": 0})", "nothing"}, {"folk.crowd(\"A\", people=\"martian\")", "martian"},
    {"folk.crowd(\"A\", never=[(\"crown\", \"boots\")])", "crown"}, {"folk.crowd(\"A\", never=[\"boots\"])", "together"}, {"folk.crowd(\"A\", never=[(\"boots\",)])", "two names"}, {"folk.crowd(\"A\", wear=[(\"over\", [])])", "nothing in it"}, {"folk.crowd(\"A\", wear=[3])", "slots"},
    {"folk.crowd(\"A\")\nfolk.crowd(\"A\")", "already"}, {"folk.kind(\"elf\", like=\"elf\")", "like"}, {"folk.kind(\"elf\", age=(40, 20))", "age"}, {"folk.kind(\"elf\", gait=[\"flying\"])", "gait"}, {"folk.kind(\"elf\", share=0)", "share"},
    {"folk.piece(\"a\", 3)", "function"}, {"folk.piece(\"a\", lambda f: None)", "what it is of"}, {"folk.piece(\"a\", lambda f: f.clip(\"Walk\"))", "no clips"}, {"folk.piece(\"a\", w(\"vest\", \"W\"), share=0)", "share"}, {"folk.piece(\"a\", w(\"vest\", \"W\"), colors={\"X\": \"#fff\"})", "X"},
    {"folk.piece(\"a\", w(\"vest\", \"W\"), colors=[])", "none"}, {"folk.piece(\"a\", w(\"vest\", \"W\"), on={\"weight\": 1.7})", "usually"}, {"folk.crowd(\"A\", wear=[\"village\", (\"skin\", [folk.piece(\"s\", lambda f: f.texture(tex.body(f)), who=[\"king\"])])])", "skin"}};
static int bad(void) {
    MakeTool *t = make_open(&(MakeSet){.threads = 1}); static char text[2048];
    for (size_t i = 0; i < COUNT(BAD); i++) {
        Mem m; CallStore said; CallWrong wrong = {0};
        mem_open(&m);
        snprintf(text, sizeof text, OWN "%s\n", BAD[i][0]);
        if (reads(t, &m, text, &said, &wrong)) SAY("%s\n  is taken\n", BAD[i][0]);
        if (!memmem(wrong.message.p, wrong.message.n, BAD[i][1], strlen(BAD[i][1]))) SAY("%s\n  says: %.*s\n  and nothing of %s\n", BAD[i][0], (int)wrong.message.n, wrong.message.p, BAD[i][1]);
        mem_close(&m);
    }
    make_close(t);
    printf("%zu refused in words that name it\n", COUNT(BAD));
    return 0;
}
static int spoilt(unsigned n) {
    MakeTool *t = make_open(&(MakeSet){.threads = 1}); uint32_t s = 7; size_t good = 0; static char text[2048];
    for (unsigned i = 0; i < n; i++) {
        Mem m; CallStore said; CallWrong wrong = {0}; const char *from = CROWDS[next(&s) % COUNT(CROWDS)];
        mem_open(&m);
        snprintf(text, sizeof text, i % 3 ? from : CROWDS[3], 9u, i);
        // In the call of the crowd itself, not in what stands before it.
        const char *at = strstr(text, "folk."); const size_t head = at ? (size_t)(at - text) : 0, long_ = strlen(text) - head; const uint32_t many = 1 + next(&s) % 2;
        for (uint32_t k = 0; k < many; k++) { static const char WITH[] = "0123456789.,()[]\"-=ae "; const uint32_t where = next(&s), what = next(&s); text[head + where % (long_ - 1)] = WITH[what % (sizeof WITH - 1)]; }
        if (reads(t, &m, text, &said, &wrong)) good++; else if (!wrong.message.n) SAY("refused without a reason: %s\n", text);
        mem_close(&m);
    }
    make_close(t);
    printf("%u spoilt, %zu of them still read\n", n, good);
    return 0;
}

// ---- made whole
#define SMALL OWN "folk.crowd(\"A\", 2, seed=2, tris=2000, size=1024, who=[folk.kind(\"man\")], wear=[(\"skin\", folk.piece(\"skin\", lambda f: f.texture(tex.body(f), size=256))), (\"legs\", folk.piece(\"trousers\", w(\"trousers\", \"Wool\"), colors=[\"#5a3a2a\", \"#2f3a44\", \"#805030\"])), (\"top\", folk.piece(\"vest\", w(\"vest\", \"Felt\"), colors=[\"#a03020\", \"#2f3a44\"]))])\n"
/// As little of a crowd as has skin and cloth: a look is made of who is made already, so what they have on and how they walk is asked once, by `made`.
#define TINY OWN "folk.crowd(\"A\", 2, seed=2, tris=2000, size=1024, moves=False, who=[folk.kind(\"man\")], wear=[(\"skin\", folk.piece(\"skin\", lambda f: f.texture(tex.body(f), size=256))), (\"top\", folk.piece(\"vest\", w(\"vest\", \"Felt\"), colors=[\"#a03020\", \"#2f3a44\"]))])\n"
/// What each look says of its materials, and how many pictures all of them have at most.
static const struct { const char *look, *has; size_t most_; } LOOKS[] = {{"look(\"voxel\")\n" TINY, "\"M_Palette\"", 3}, {"look(\"toon\", size=256)\n" TINY, "\"bands\":3", 3}, {"look(\"painted\", size=256)\n" TINY, "\"M_A_Painted\"", 3},
    {"look(\"lowpoly\")\n" TINY, "\"M_Palette\"", 3}, {"look(\"clay\", size=256)\n" TINY, "\"M_A_Clay\"", 3}, {"look(\"paper\")\n" TINY, "\"M_Card\"", 3}, {"look(\"retro\")\n" TINY, "\"crisp\":true", 3}};
static uint32_t u32(const uint8_t *p) { uint32_t x; memcpy(&x, p, 4); return x; }
static uint64_t made_by(unsigned threads, const char *text, const char *has, size_t most_, size_t *files, size_t *bytes) {
    MakeTool *t = make_open(&(MakeSet){.threads = threads}); Mem m; MakeFiles out; MakeNotes notes; MakeWrong wrong; uint64_t h = 14695981039346656037u; size_t models = 0, pictures = 0;
    mem_open(&m);
    const MakeAsk ask = {.file = "folk.star", .text = text, .n = strlen(text)};
    if (!make_recipe(t, &m, &ask, &out, &notes, &wrong)) SAY("%u: %s\n", wrong.line, wrong.message);
    for (size_t i = 0; i < out.n; i++) {
        const MakeFile *f = &out.p[i];
        h = hashed(hashed(h, f->name, strlen(f->name)), f->b.p, f->b.n); *bytes += f->b.n;
        if (strstr(f->name, ".png")) pictures++;
        if (!strstr(f->name, ".glb")) continue;
        models++;
        if (f->b.n < 20 || memcmp(f->b.p, "glTF", 4)) SAY("%s is no model\n", f->name);
        const char *j = (const char *)f->b.p + 20; const size_t n = u32(f->b.p + 12);
        if (!strcmp(has, "\"M_Palette\"")) { if (memmem(j, n, "\"tint\"", 6)) SAY("%s wears swatches, and colours of its points too\n", f->name); }
        else if (!memmem(j, n, "\"COLOR_0\"", 9) || !memmem(j, n, "\"tint\":true", 11)) SAY("%s has no colours of its own in its points\n", f->name);
        if (!memmem(j, n, has, strlen(has))) SAY("%s has no %s\n", f->name, has);
        if (memmem(j, n, "NaN", 3) || memmem(j, n, "nan", 3)) SAY("%s has numbers that are none\n", f->name);
    }
    *files = out.n;
    if (getenv("SAID")) for (size_t i = 0; i < out.n; i++) printf("  %s %zu\n", out.p[i].name, out.p[i].b.n);
    if (models < 2 || pictures > most_) SAY("%zu models and %zu pictures of two people\n", models, pictures);
    mem_close(&m);
    make_close(t);
    return h;
}
static int made(unsigned threads) {
    size_t files = 0, bytes = 0, f = 0, b = 0; const uint64_t one = made_by(threads, SMALL, "\"M_A\"", 6, &files, &bytes);
    // What is slow under the checkers is made once there: that it is the same is asked of the plain one.
#if !__has_feature(thread_sanitizer) && !__has_feature(address_sanitizer) && !__has_feature(memory_sanitizer)
    if (made_by(1, SMALL, "\"M_A\"", 6, &f, &b) != one) SAY("%u threads make others than one\n", threads);
#else
    (void)f, (void)b, (void)one;
#endif
    printf("%zu files, %zu bytes on %u threads\n", files, bytes, threads);
    return 0;
}
static int look(unsigned i) {
    size_t files = 0, bytes = 0, f = 0, b = 0;
    if (i >= COUNT(LOOKS)) return 1;
    const uint64_t one = made_by(3, LOOKS[i].look, LOOKS[i].has, LOOKS[i].most_, &files, &bytes);
#if !__has_feature(thread_sanitizer) && !__has_feature(address_sanitizer) && !__has_feature(memory_sanitizer)
    // (Each look goes over whoever is made: that threads make no other is asked of the one that lays most, and of the crowd itself.)
    if (!i && made_by(1, LOOKS[i].look, LOOKS[i].has, LOOKS[i].most_, &f, &b) != one) SAY("%.20s: 3 threads make others than one\n", LOOKS[i].look);
#else
    (void)f, (void)b, (void)one;
#endif
    printf("%zu files, %zu bytes\n", files, bytes);
    return 0;
}
/// Legs so long, an ankle so high and a ball so far before it.
static Joints legs_of(Mem *m, float hips, float knee, float ankle, float ball) {
    Joints o = {0}; const Quat still = {{0.f, 0.f, 0.f, 1.f}}; const V3 one = v3(1.f, 1.f, 1.f);
    #define BONE(name_, up, x, y, z) PUSH(m, o, ((Joint){.name = name_, .parent = up, .rest = {.t = v3(x, y, z), .r = still, .s = one}}))
    BONE("root", NO_BONE, 0.f, 0.f, 0.f); BONE("pelvis", 0, 0.f, 0.f, hips);
    BONE("thigh_l", 1, .1f, 0.f, -.05f); BONE("calf_l", 2, 0.f, -.01f, knee - hips + .05f); BONE("foot_l", 3, 0.f, .01f, ankle - knee); BONE("ball_l", 4, 0.f, -ball, -.6f * ankle);
    BONE("thigh_r", 1, -.1f, 0.f, -.05f); BONE("calf_r", 6, 0.f, -.01f, knee - hips + .05f); BONE("foot_r", 7, 0.f, .01f, ankle - knee); BONE("ball_r", 8, 0.f, -ball, -.6f * ankle);
    #undef BONE
    return o;
}
static int steps(void) {
    enum { FRAMES = 25 }; Mem m; mem_open(&m);
    const Joints his = legs_of(&m, .95f, .50f, .08f, .13f), mine = legs_of(&m, .86f, .46f, .11f, .10f); Clip c = {.name = "Walk", .fps = 30.f}; Quat tilts[FRAMES]; const float step = .65f, lift = .03f; float worst = 0.f;
    for (int i = 0; i < FRAMES; i++) {
        // Down on the heel, flat, up on the ball, while the ground goes by at one speed.
        const float up = i < 7 ? .33f * (1.f - (float)i / 6.f) : i > 15 ? -.5f * (float)(i - 15) / 9.f : 0.f; const V3 pivot = v3(0.f, i > 15 ? -.13f : 0.f, -.08f), stands = v3(.1f, -.24f + .02f * (float)i + pivot.c[1], 0.f);
        Pose p = {0};
        SPOT(tilts, i) = quat_axis(v3(1.f, 0.f, 0.f), -up);
        for (size_t j = 0; j < his.n; j++) PUSH(&m, p, his.p[j].rest);
        const V3 foot = sub(stands, quat_turn(tilts[i], pivot));
        // Where the ankle is to be is all that is asked of his leg: it is as long as it has to be.
        p.p[4].r = tilts[i]; p.p[4].t = sub(foot, v3(.1f, -.01f, his.p[1].rest.t.c[2] - .05f + his.p[3].rest.t.c[2]));
        PUSH(&m, c.frames, p);
    }
    const FolkGirth none = {0}; const Clip o = folk_walk(&m, &c, &his, &mine, &none, lift, 1.f, step, "Walk"); const float legs = (.86f - lift) / .95f; float from = 0.f;
    if (o.frames.n != FRAMES) SAY("%zu frames of %d\n", o.frames.n, FRAMES);
    for (int i = 0; i < FRAMES; i++) {
        Pose at = {0}; rig_globals(&m, &mine, AT(o.frames, i), &at);
        const V3 on = add(at.p[4].t, quat_turn(at.p[4].r, v3(0.f, i > 15 ? -.10f : 0.f, -.11f))); const float y = on.c[1] + (i > 15 ? .10f : 0.f) - .02f * (float)i * legs * step;
        if (!i) from = y;
        worst = mostf(worst, mostf(fabsf(y - from), fabsf(on.c[2])));
    }
    if (worst > .002f) SAY("a foot that stands slides %.1f mm\n", (double)(worst * 1e3f));
    printf("a foot that stands stays within %.2f mm\n", (double)(worst * 1e3f));
    mem_close(&m);
    return 0;
}
int main(int n, char **a) {
    const char *what = n > 1 ? a[1] : ""; const unsigned many = n > 2 ? (unsigned)atoi(a[2]) : 1;
    if (!strcmp(what, "who")) return who(many);
    if (!strcmp(what, "bad")) return bad();
    if (!strcmp(what, "spoilt")) return spoilt(many);
    if (!strcmp(what, "steps")) return steps();
    if (!strcmp(what, "look")) return look(many);
    if (!strcmp(what, "made")) return made(many);
    puts("test who|bad|spoilt|steps|look|made <n>");
    return 1;
}
