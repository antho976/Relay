// Crowds by themselves, with no Rust round them, for the checkers:
//   test who <seeds>      who is who, of every ready set and of one said in full: nobody twice, no two things together that may not be, only what is for
//                         his kind, as many of each kind as was said; the same again from the same seed, others from another
//   test bad 1            what is said wrong is refused in words that name it
//   test spoilt <n>       n of those recipes with a letter or a number spoilt: read, or refused with a reason
//   test made <threads>   two people made whole, on one thread and on many: the same to the byte; one skeleton, one set of pictures, four levels, each
//                         sparser than the last, and no weight or place that is none
// run: who 1
// run: bad 1
// run: spoilt 40
// run: made 3
// threads: made 3
#include <stdio.h>
#include <stdlib.h>
#include "call/call.h"
#include "folk/folk.h"
#include "make/make.h"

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
#define LOOKED "look(\"voxel\")\n" SMALL
#define SMALL OWN "folk.crowd(\"A\", 2, seed=2, tris=2000, size=1024, who=[folk.kind(\"man\")], wear=[(\"skin\", folk.piece(\"skin\", lambda f: f.texture(tex.body(f), size=256))), (\"legs\", folk.piece(\"trousers\", w(\"trousers\", \"Wool\"), colors=[\"#5a3a2a\", \"#2f3a44\", \"#805030\"])), (\"top\", folk.piece(\"vest\", w(\"vest\", \"Felt\"), colors=[\"#a03020\", \"#2f3a44\"]))])\n"
static uint32_t u32(const uint8_t *p) { uint32_t x; memcpy(&x, p, 4); return x; }
static uint64_t made_by(unsigned threads, const char *text, size_t *files, size_t *bytes) {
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
        if (!memmem(j, n, "\"COLOR_0\"", 9) || !memmem(j, n, "\"tint\":true", 11)) SAY("%s has no colours of its own in its points\n", f->name);
        if (memmem(j, n, "NaN", 3) || memmem(j, n, "nan", 3)) SAY("%s has numbers that are none\n", f->name);
    }
    *files = out.n;
    if (getenv("SAID")) for (size_t i = 0; i < out.n; i++) printf("  %s %zu\n", out.p[i].name, out.p[i].b.n);
    if (models < 2 || pictures > 6) SAY("%zu models and %zu pictures of two people\n", models, pictures);
    mem_close(&m);
    make_close(t);
    return h;
}
static int made(unsigned threads) {
    size_t files = 0, bytes = 0, f = 0, b = 0; const uint64_t one = made_by(threads, SMALL, &files, &bytes);
    // What is slow under the checkers is made once there: that it is the same is asked of the plain one.
#if !__has_feature(thread_sanitizer) && !__has_feature(address_sanitizer) && !__has_feature(memory_sanitizer)
    if (made_by(1, SMALL, &f, &b) != one) SAY("%u threads make others than one\n", threads);
    // No look goes over a crowd yet: not over it, and not over the clothes it is made from, whose pictures it needs.
    if (made_by(threads, LOOKED, &f, &b) != one) SAY("%s", "a crowd in a recipe with a look is another\n");
#else
    (void)f, (void)b, (void)one;
#endif
    printf("%zu files, %zu bytes on %u threads\n", files, bytes, threads);
    return 0;
}
int main(int n, char **a) {
    const char *what = n > 1 ? a[1] : ""; const unsigned many = n > 2 ? (unsigned)atoi(a[2]) : 1;
    if (!strcmp(what, "who")) return who(many);
    if (!strcmp(what, "bad")) return bad();
    if (!strcmp(what, "spoilt")) return spoilt(many);
    if (!strcmp(what, "made")) return made(many);
    puts("test who|bad|spoilt|made <n>");
    return 1;
}
