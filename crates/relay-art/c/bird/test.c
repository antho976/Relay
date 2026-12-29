// Birds by themselves, with no Rust round them, for the tools check.sh has: some made whole and painted, with all their sliders at their ends, then
// folded and flown: no feather of a wing may bend or tear however far it shuts, a loop ends where it began, and what is not said of a bird is refused
// in words.
//   test made <threads> <from> <to>   those kinds, their skins, feathers and coats      test odd <threads> <n>   n of them with odd sliders
//   test fold <from> <to>   their wings through everything they do                      test move <from> <to>   what they do, right and wrong
// run: made 1 0 3
// run: made 2 3 6
// run: made 1 6 9
// run: made 2 9 12
// run: made 1 12 14
// run: odd 1 4
// run: fold 0 5
// run: fold 5 10
// run: fold 10 14
// run: move 0 7
// run: move 7 14
// threads: made 4 2 4
#include <stdio.h>
#include <stdlib.h>
#include "bird/plume.h"

static uint64_t sum = 14695981039346656037u;
static void put(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 1099511628211u; }
static void num(float x) { uint32_t b; if (x != x) x = 0.f; copy(&b, &x, 4); put(&b, 4); }          // a NaN has a sign that two compilers may not agree on
static uint32_t dice = 11;
static uint32_t die(uint32_t n) { dice = dice * 1664525u + 1013904223u; return (dice >> 8) % n; }
static double part(void) { return (double)die(10000) / 10000.; }
#define SAY(...) do { fprintf(stderr, __VA_ARGS__); fputc('\n', stderr); exit(1); } while (0)

/// Every edge of a thing that is shut lies on two faces, once each way.
static int by_edge(const void *a, const void *b) { const uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b; return (x > y) - (x < y); }
LIST(uint64_t, Rims);
static size_t open_edges(Mem *m, const HumanGroup *g) {
    Rims e = {0}, f = {0};
    for (size_t t = 0; t < g->tris.n; t++) for (int k = 0; k < 3; k++) {
        const uint64_t a = AT(g->tris, t).v[k], b = AT(g->tris, t).v[(k + 1) % 3];
        PUSH(m, e, a << 32 | b); PUSH(m, f, b << 32 | a);
    }
    if (!e.n) return 0;
    qsort(e.p, e.n, sizeof *e.p, by_edge), qsort(f.p, f.n, sizeof *f.p, by_edge);
    size_t open = 0, i = 0, j = 0;
    while (i < e.n || j < f.n) { if (i < e.n && j < f.n && e.p[i] == f.p[j]) i++, j++; else { open++; if (j >= f.n || (i < e.n && e.p[i] < f.p[j])) i++; else j++; } }
    return open;
}
static void sound(Mem *m, const char *kind, const Human *h, uint32_t tris) {
    size_t all = 0;
    for (size_t i = 0; i < h->parts.n; i++) {
        const HumanGroup *g = &AT(h->parts, i);
        all += g->tris.n;
        if (g->hang.n != g->at.n || g->mats.n != g->tris.n) SAY("%s: a part whose lists do not go together", kind);
        for (size_t v = 0; v < g->at.n; v++) {
            const V3 p = AT(g->at, v);
            float by = 0.f;
            const Shares on = AT(g->hang, v);
            for (size_t k = 0; k < on.n; k++) { by += AT(on, k).by; if (AT(on, k).bone >= h->names.n) SAY("%s: held by a bone there is none of", kind); }
            if (!(fabsf(by - 1.f) < .02f)) SAY("%s: a point of %s is held %.3f", kind, AT(g->mats, 0), (double)by);
            if (!(len(p) < 1e3f)) SAY("%s: a point of %s is nowhere", kind, AT(g->mats, 0));
            for (int k = 0; k < 3; k++) num(p.c[k]);
        }
        // An eye is the front half of its ball: the back is in the head.
        const size_t open = strcmp(AT(g->mats, 0), "Eye") ? open_edges(m, g) : 0;
        if (open) SAY("%s: %zu open edges in its %s", kind, open, AT(g->mats, 0));
    }
    if (all < tris / 2 || all > tris * 2 + 9000) SAY("%s: %zu triangles where %u were asked", kind, all, tris);
}
static void painted(Mem *m, const RBirdRecipe *r, const Human *h, unsigned threads) {
    const char *const *coats = bird_coats(r->kind), *why = "";
    for (size_t i = 0; coats[i]; i++) {
        RTextMats mats = {0};
        const BirdLooks k = {.coat = {coats[i], strlen(coats[i])}, .seed = 3};
        if (!bird_looks(m, r, &k, &mats, &why)) SAY("%s: no coat %s: %s", r->kind.p, coats[i], why);
        put(&mats.n, sizeof mats.n);
    }
    const RBird of = {.of = r};
    const HumanGroup *skin = &AT(h->parts, 0);
    const void *laid = bird_plumes(m, &of, skin->at, skin->tris, threads);
    V3s p = {0}, n = {0};
    for (size_t i = 0; i < skin->at.n; i += 1 + skin->at.n / 400) { PUSH(m, p, AT(skin->at, i)); PUSH(m, n, AT(skin->up, i)); }
    struct { PlumeSaid *p; size_t n, cap; } out = {0};
    SIZED(m, out, p.n);
    static const char MARKS[] = "bBsktchi.bBsktch11122233344455560123456789012345";
    bird_plume(&of, (Text){MARKS, 48}, laid, p, n, NULL, .002f, out.p);
    for (size_t i = 0; i < p.n; i++) for (int k = 0; k < 8; k++) num(AT(out, i).v[k]);
}
static void make(Mem *m, const RBirdRecipe *r, unsigned threads, Human *h) {
    const char *why = "";
    if (!bird_make(m, r, threads, h, &why)) SAY("%s: %s", r->kind.p, why);
    sound(m, r->kind.p, h, r->tris);
}
static RBirdRecipe usual(size_t kind) { RBirdRecipe r; if (!bird_of(bird_KINDS[kind].name, &r)) SAY("no %s", bird_KINDS[kind].name); r.tris = 8000; return r; }

// ---- what it does, on its bones: as a game does it, each bone's turn and place beside its parent's
typedef struct { Quat turn; V3 at; } Stood;
LIST(Stood, Stoods);
static Stoods stood(Mem *m, const SkelBones *b, const BirdMoved *o, size_t frame) {
    Stoods s = {0};
    for (size_t i = 0; i < b->n; i++) {
        D3 rot = d3(0., 0., 0.), at = d3(0., 0., 0.);
        const SkelBone *one = &AT(*b, i);
        for (size_t t = 0; t < o->tracks.n; t++) if (!strcmp(AT(o->tracks, t).bone, one->name)) { const BirdKey *k = &AT(AT(o->tracks, t).keys, frame); rot = k->rot, at = k->at; }
        const Quat own = quat_mul(quat_axis(v3(0.f, 0.f, 1.f), to_radians((float)rot.c[2])), quat_mul(quat_axis(v3(0.f, 1.f, 0.f), to_radians((float)rot.c[1])), quat_axis(v3(1.f, 0.f, 0.f), to_radians((float)rot.c[0]))));
        Stood me = {own, add(one->at, v3((float)at.c[0], (float)at.c[1], (float)at.c[2]))};
        if (one->on) {
            const size_t up = bird_id(b, one->on);
            const Stood *p = &AT(s, up);
            me.turn = quat_norm(quat_mul(p->turn, own));
            me.at = add(p->at, quat_turn(p->turn, sub(me.at, AT(*b, up).at)));
        }
        PUSH(m, s, me);
    }
    return s;
}
static V3 goes(const SkelBones *b, const Stoods *s, const Shares *on, V3 p) {
    V3 o = v3(0.f, 0.f, 0.f);
    for (size_t k = 0; k < on->n; k++) { const Share h = AT(*on, k); o = add(o, mul(add(AT(*s, h.bone).at, quat_turn(AT(*s, h.bone).turn, sub(p, AT(*b, h.bone).at))), h.by)); }
    return o;
}
static void folds(size_t kind) {
    Mem own, *m = &own;
    mem_open(m);
    const RBirdRecipe r = usual(kind);
    const char *why = "";
    Human h;
    SkelBones b = {0};
    make(m, &r, 1, &h);
    if (!bird_bones(m, &r, &b, &why)) SAY("%s", why);
    float worst = 1.f;
    for (size_t a = 0; a < BIRD_ACTS; a++) {
        BirdMoved o;
        Mem step, *q = &step;
        mem_open(q);
        const BirdAsk ask = {.much = 1.};
        if (!bird_moved(q, &r, &bird_ACTS[a], &ask, 30., &o, &why)) { mem_close(q); continue; }
        const size_t frames = place(round(o.seconds * 30.)) + 1;
        for (size_t f = 0; f < frames; f += 1 + frames / 7) {
            const Stoods s = stood(q, &b, &o, f);
            // The two parts after the skin are the wing's feathers: each edge of each stays as long as it was made, but for the little the outer ones bend.
            for (size_t g = 1; g < 3; g++) {
                const HumanGroup *w = &AT(h.parts, g);
                if (strcmp(AT(w->mats, 0), "Feather")) SAY("%s: part %zu is %s", r.kind.p, g, AT(w->mats, 0));
                V3s at = {0};
                for (size_t v = 0; v < w->at.n; v++) PUSH(q, at, goes(&b, &s, &AT(w->hang, v), AT(w->at, v)));
                for (size_t t = 0; t < w->tris.n; t++) for (int k = 0; k < 3; k++) {
                    const uint32_t i = AT(w->tris, t).v[k], j = AT(w->tris, t).v[(k + 1) % 3];
                    const float was = len(sub(AT(w->at, i), AT(w->at, j))), now = len(sub(AT(at, i), AT(at, j)));
                    if (was < .002f * (float)r.height) continue;
                    worst = mostf(worst, mostf(now / was, was / mostf(now, 1e-9f)));
                }
            }
        }
        mem_close(q);
    }
    if (!(worst < 1.2f)) SAY("%s: a feather is drawn out %.2f times", r.kind.p, (double)worst);
    printf("%s: no feather longer or shorter than %.2f times\n", r.kind.p, (double)worst);
    mem_close(m);
}
static void moves(size_t kind) {
    Mem own, *m = &own;
    mem_open(m);
    size_t right = 0, wrong = 0;
    for (int i = 0; i < 60; i++) {
        RBirdRecipe r = usual(kind);
        if (i >= BIRD_ACTS) for (size_t k = 0; k < BIRD_BODY; k++) if (die(3) == 0) *bird_slider(&r, bird_BODY[k].name) = bird_BODY[k].least + (bird_BODY[k].most - bird_BODY[k].least) * part();
        const BirdAct *act = &bird_ACTS[i < BIRD_ACTS ? (uint32_t)i : die(BIRD_ACTS)];
        BirdAsk ask = {.much = 1.};
        if (i >= BIRD_ACTS) {
            // One at a time: in what order the numbers of a list are drawn is the compiler's.
            ask.much = 2. * part();
            if (act->runs && die(2)) ask.speed = .05 + 6. * part();
            if (die(2)) ask.seconds = .3 + 4. * part();
            if (act->flies) ask.bank = 150. * part() - 75.;
            ask.branch = die(2) ? .3 * part() : 0.;
            ask.travel = act->runs && die(2);
        }
        BirdMoved o;
        const char *why = NULL;
        const double fps = i % 2 ? 30. : 24.;
        if (!bird_moved(m, &r, act, &ask, fps, &o, &why)) { if (!why) SAY("refused without a word"); wrong++; put(why, strlen(why)); continue; }
        right++;
        if (o.looped != act->looped || !(o.seconds > 0.)) SAY("%s %s: %g s", r.kind.p, act->name, o.seconds);
        for (size_t c = 0; c < o.cues.n; c++) if (!(AT(o.cues, c).at >= 0. && AT(o.cues, c).at <= o.seconds)) SAY("%s %s: the cue %s is at %g of %g s", r.kind.p, act->name, AT(o.cues, c).name, AT(o.cues, c).at, o.seconds);
        for (size_t t = 0; t < o.tracks.n; t++) {
            const BirdTrack *k = &AT(o.tracks, t);
            const BirdKey *a = &AT(k->keys, 0), *z = &AT(k->keys, k->keys.n - 1);
            for (size_t j = 0; j < k->keys.n; j++) for (int c = 0; c < 3; c++) { const BirdKey *x = &AT(k->keys, j); if (!(fabs(x->rot.c[c]) < 1e5 && fabs(x->at.c[c]) < 1e3)) SAY("%s %s: %s goes nowhere", r.kind.p, act->name, k->bone); num((float)x->rot.c[c]); }
            // A loop ends as it began, whole turns aside.
            if (act->looped && !(ask.travel && !strcmp(k->bone, "root"))) for (int c = 0; c < 3; c++) if (fabs(remainder(a->rot.c[c] - z->rot.c[c], 360.)) > .02 || fabs(a->at.c[c] - z->at.c[c]) > 1e-4) SAY("%s %s: %s does not end where it began", r.kind.p, act->name, k->bone);
        }
    }
    printf("%s: %zu moves, %zu refused\n", bird_KINDS[kind].name, right, wrong);
    mem_close(m);
}
/// One act ends as the next begins: up from standing into the beat of its wings, and out of that down to standing.
static void meets(size_t kind) {
    static const char *const PAIRS[][2] = {{"take_off", "flap"}, {"peck", "peck"}, {"call", "call"}, {"flap", "land"}};
    Mem own, *m = &own;
    mem_open(m);
    const RBirdRecipe r = usual(kind);
    for (size_t p = 0; p < sizeof PAIRS / sizeof *PAIRS; p++) {
        BirdMoved o[2];
        const char *why;
        bool both = true;
        for (int s = 0; s < 2; s++) for (size_t a = 0; a < BIRD_ACTS; a++) if (!strcmp(bird_ACTS[a].name, PAIRS[p][s])) { const BirdAsk ask = {.much = 1.}; both &= bird_moved(m, &r, &bird_ACTS[a], &ask, 30., &o[s], &why); }
        for (size_t t = 0; both && t < o[0].tracks.n; t++) for (size_t u = 0; u < o[1].tracks.n; u++) {
            const BirdTrack *a = &AT(o[0].tracks, t), *b = &AT(o[1].tracks, u);
            if (strcmp(a->bone, b->bone)) continue;
            for (int c = 0; c < 3; c++) if (fabs(remainder(AT(a->keys, a->keys.n - 1).rot.c[c] - AT(b->keys, 0).rot.c[c], 360.)) > 6.) SAY("%s: %s ends with %s turned %.1f degrees from how %s begins", r.kind.p, PAIRS[p][0], a->bone, AT(a->keys, a->keys.n - 1).rot.c[c] - AT(b->keys, 0).rot.c[c], PAIRS[p][1]);
        }
    }
    mem_close(m);
}

int main(int argc, char **argv) {
    if (argc < 4) return 2;
    const char *what = argv[1];
    const unsigned threads = (unsigned)atoi(argv[2]);
    if (!strcmp(what, "made") && argc > 4) for (int k = atoi(argv[3]); k < atoi(argv[4]); k++) {
        Mem own, *m = &own;
        mem_open(m);
        const RBirdRecipe r = usual((size_t)k);
        Human h;
        make(m, &r, threads, &h);
        painted(m, &r, &h, threads);
        mem_close(m);
    } else if (!strcmp(what, "odd")) for (int i = 0; i < atoi(argv[3]); i++) {
        Mem own, *m = &own;
        mem_open(m);
        RBirdRecipe r = usual(die(BIRD_KINDS));
        // All the way to one end or the other, and a few between.
        for (size_t k = 0; k < BIRD_BODY; k++) { const uint32_t to = die(3); const double t = to == 2 ? part() : (double)to; *bird_slider(&r, bird_BODY[k].name) = bird_BODY[k].least + (bird_BODY[k].most - bird_BODY[k].least) * t; }
        r.seed = die(1000);
        Human h;
        make(m, &r, threads, &h);
        mem_close(m);
    } else if (!strcmp(what, "fold")) for (int k = atoi(argv[2]); k < atoi(argv[3]); k++) folds((size_t)k);
    else if (!strcmp(what, "move")) for (int k = atoi(argv[2]); k < atoi(argv[3]); k++) moves((size_t)k), meets((size_t)k);
    else return 2;
    printf("%s %016llx\n", what, (unsigned long long)sum);
    return 0;
}
