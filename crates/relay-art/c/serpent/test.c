// Snakes, worms, tentacles and slime by themselves, for the checkers:
//   test all <threads>   every kind: its bones, its pieces and what holds them, its scales and its paint, every act that is one of its
//   test ways 1          what the acts promise: a snake leaves the way it went on by nowhere, a tentacle's tip is where it was sent, one wound round a
//                        post is not in it, a strike hits, nothing is under the floor, no bone is drawn out
//   test bad <n>         n of them with the least and the most that a call lets through, lines that turn back on themselves, points in one place
// run: all 1
// run: ways 1
// run: bad 60
// threads: all 8
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "serpent/serpent.h"

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
typedef struct { uint64_t sum; size_t pieces, points, clips, refused; } Told;
static void put(Told *t, const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) t->sum = (t->sum ^ b[i]) * 1099511628211u; }
static void num(Told *t, double x) { uint64_t b; if (x != x) x = 0.; memcpy(&b, &x, 8); put(t, &b, 8); }      // a NaN has a sign that two compilers may not agree on
static void three(Told *t, V3 v) { for (int k = 0; k < 3; k++) num(t, (double)v.c[k]); }
static const char *none_near(void *of, const char *name, const char *const *names, size_t n) { (void)of; (void)name; return n ? names[0] : NULL; }
static const NearAsk NEAR = {NULL, none_near};
static Text said(const char *w) { return (Text){w, strlen(w)}; }
static void must(bool is, const char *what, const char *of) { if (!is) { fprintf(stderr, "%s: %s\n", of, what); exit(1); } }
static bool spoil;
/// Now and then the least or the most that a call lets through (call/serpent.c), or next to nothing more than the least.
static double sp(uint32_t *s, double x, double lo, double hi) { if (!spoil || next(s) % 7) return x; const uint32_t k = next(s) % 3; return k == 0 ? lo : k == 1 ? hi : lo + 1e-6; }

/// The figure a recipe would make of it: its bones under a root, and all its skins as one mesh.
static Figure made(Mem *m, const RSerpent *r, Told *t) {
    Figure f = {.name = "f"}; const SerpentBones b = serpent_bones(m, r); V3s stands = {0}; Quats turned = {0};
    PUSH(m, f.joints, ((Joint){.name = "root", .parent = NO_BONE, .rest = TRS_HERE})); PUSH(m, stands, v3(0.f, 0.f, 0.f)); PUSH(m, turned, STILL);
    for (size_t i = 0; i < b.n; i++) {
        const SerpentBone *x = &b.p[i]; const size_t on = x->on ? rig_joint(&f, x->on) : NO_BONE, up = on == NO_BONE ? 0 : on; const Quat back = quat_inv(turned.p[up]);
        PUSH(m, f.joints, ((Joint){.name = x->name, .parent = up, .rest = {quat_turn(back, sub(x->at, stands.p[up])), quat_norm(quat_mul(back, x->turn)), {{1.f, 1.f, 1.f}}}})); PUSH(m, stands, x->at); PUSH(m, turned, x->turn);
        three(t, x->at);
    }
    for (uint32_t k = 0; k < SERPENT_PIECES; k++) {
        const char *stuff = serpent_stuff(r, k); Mesh one = {0}; SharesList held = {0};
        if (!stuff) continue;
        const char *why = serpent_mesh(m, r, k, &one); if (why) { must(spoil, why, stuff); t->refused++; continue; }
        t->pieces++; t->points += one.at.n; for (size_t i = 0; i < one.at.n; i += 5) three(t, one.at.p[i]);
        const uint32_t from = (uint32_t)f.mesh.at.n; const char *own = serpent_rides(m, r, k); double whole = 0.;
        if (!own) must(serpent_hold(m, r, k, &f.joints, one.at, &held) || spoil, "a bone that holds it is not there", stuff);
        for (size_t i = 0; i < one.at.n; i++) {
            Hang h = own || i >= held.n ? rig_whole(own && rig_joint(&f, own) != NO_BONE ? rig_joint(&f, own) : 0) : rig_hang(held.p[i]); float all = 0.f; for (int q = 0; q < HANGS; q++) all += h.c[q].by;
            must(spoil || fabsf(all - 1.f) < 1e-4f, "what holds a point is not one in all", stuff);
            PUSH(m, f.mesh.at, one.at.p[i]); PUSH(m, f.skin, h);
        }
        for (size_t i = 0; i < one.corners.n; i++) { must(one.corners.p[i] < one.at.n, "a corner that is not there", stuff); if (i % 3 == 0) PUSH(m, f.mesh.from, (uint32_t)f.mesh.corners.n); PUSH(m, f.mesh.corners, from + one.corners.p[i]); }
        for (size_t i = 0; i + 1 < one.from.n; i++) { must(one.from.p[i + 1] == one.from.p[i] + 3, "a face that is no triangle", stuff); const uint32_t *q = &one.corners.p[one.from.p[i]]; whole += (double)dot(one.at.p[q[0]], cross(one.at.p[q[1]], one.at.p[q[2]])); }
        // Inside out it would hold less than nothing. A mouth is looked into.
        if (k != SERPENT_MOUTH) must(spoil || whole > 0., "it is inside out", stuff);
    }
    PUSH(m, f.mesh.from, (uint32_t)f.mesh.corners.n);
    return f;
}
static RSerpent usual(Mem *m, const char *kind) { RSerpent r; must(serpent_usual(said(kind), &r), "no such kind", kind); serpent_laid(m, &r, 0.); return r; }
static RSerpentAct act(const char *what) { return (RSerpentAct){.what = said(what), .row = said("body"), .much = 1., .fade = .25, .seed = 3}; }
static RSpotMay there(Mem *m, double x, double y, double z) { RSpot *o; { size_t cap = 0; o = mem_grow(m, NULL, &cap, 1, sizeof *o); } *o = (RSpot){.is = SPOT_AT, .at = d3(x, y, z)}; return o; }
/// A clip of one act; NULL where that is not for it.
static Clip *moved(Mem *m, const Figure *f, const RSerpentAct *a, const char **why) {
    const double long_ = serpent_takes(m, f, a, NEAR, why);
    if (!(long_ > 0.) || long_ > 60.) return NULL;
    Clip *c; { size_t cap = 0; c = mem_grow(m, NULL, &cap, 1, sizeof *c); } *c = (Clip){.name = "c", .fps = 30.f, .looped = serpent_rounds(a->what, a->path.n > 0)};
    for (size_t i = 0, n = (size_t)(long_ * 30.) + 1; i < n; i++) PUSH(m, c->frames, rig_rest(m, f));
    return serpent_act(m, f, c, a, 0, NEAR, why) ? c : NULL;
}
static void one(Told *t, uint32_t s, const char *kind) {
    Mem mem, *m = &mem; mem_open(m); RSerpent r = usual(m, kind); const char *why = NULL;
    r.thick = sp(&s, r.thick, 1e-4, .49 * serpent_kind(r.kind)->long_); r.head = sp(&s, r.head, r.head > 0. ? .5 : 0., 2.5); r.hood = sp(&s, r.hood, 0., 2.); r.rattle = sp(&s, r.rattle, 0., 2.5); for (int k = 0; k < 3; k++) r.up.c[k] = sp(&s, r.up.c[k], 0., -1.);
    r.tris = 2400;
    if (spoil) { if (next(&s) % 5 == 0) r.bones = 3 + next(&s) % 118; if (next(&s) % 5 == 0) r.tris = 60 + next(&s) % 90; if (r.suckers) r.suckers = next(&s) % 5; }
    // Points in one place, a line that turns back on itself, two points alone.
    for (size_t i = 0; spoil && i < r.line.n; i++) if (next(&s) % 11 == 0) { if (next(&s) % 2) r.line.p[i] = r.line.p[0]; else r.line.p[i].c[i % 3] = sp(&s, .1, -40., 40.); }
    if (spoil && next(&s) % 6 == 0) r.line.n = 2;
    const Figure f = made(m, &r, t); Morphs shapes = {0}; Ids part = {0}; for (size_t i = 0; i < f.mesh.at.n; i++) PUSH(m, part, 1);
    serpent_shapes(m, &r, f.mesh.at, part, 1, &shapes); for (size_t i = 0; i < shapes.n; i++) num(t, (double)shapes.p[i].moves.n);
    // What a field reads of it, and all it is painted with.
    RSerpents all = {0}; PUSH(m, all, r); const SerpentLore *l = serpent_lore(m, &all);
    for (size_t i = 0; i < f.mesh.at.n; i += 9) { SerpentSeen seen; serpent_see(l, f.mesh.at.p[i], .001f, &seen); for (uint32_t k = 0; k < 12; k++) num(t, (double)serpent_tell(&seen, (RSerpentIs)k, said(serpent_DRAWN[i % 7]))); }
    const SerpentKind *k = serpent_kind(r.kind);
    for (int i = 0; i < 8 && k->coats[i]; i++) {
        SerpentLooks looks = {.coat = said(k->coats[i]), .seed = next(&s)}; looks.wear = sp(&s, .3, 0., 1.); looks.wet = sp(&s, .2, 0., 1.); RTextMats mats = {0};
        must(serpent_painted(m, all.p, 1, &looks, &mats), "a coat it is said to have", k->coats[i]); num(t, (double)mats.n);
    }
    for (size_t i = 0; serpent_ACTS[i]; i++) {
        RSerpentAct a = act(serpent_ACTS[i]); a.to = there(m, .1, -.4, .2); for (int q = 0; q < 3; q++) a.to->at.c[q] = sp(&s, a.to->at.c[q], -900., 900.);
        a.much = sp(&s, 1., 0., 3.); a.hold = sp(&s, 0., 0., 9.); a.turns = sp(&s, 0., -20., 20.); a.seconds.is = next(&s) % 3 == 0; a.seconds.v = sp(&s, 1.2, .05, 9.);
        if (spoil) { a.speed.is = next(&s) % 3 == 0; a.speed.v = sp(&s, .4, .001, 100.); a.high.is = next(&s) % 3 == 0; a.high.v = sp(&s, .4, 0., 500.); a.far.is = next(&s) % 3 == 0; a.far.v = sp(&s, .4, .0001, 500.); a.r.is = next(&s) % 3 == 0; a.r.v = sp(&s, .1, .0001, 100.); }
        if (spoil && next(&s) % 5 == 0) for (int q = 0; q < 3; q++) { D3 p = d3(.3 * q, -.2 * q, 0.); p.c[q] = sp(&s, p.c[q], -900., 900.); PUSH(m, a.path, p); }
        why = NULL; const Clip *c = moved(m, &f, &a, &why);
        if (!c) { t->refused++; continue; }
        t->clips++;
        for (size_t j = 0; j < c->frames.n; j += 3) for (size_t q = 0; q < c->frames.p[j].n; q++) {
            const Trs *x = &c->frames.p[j].p[q]; three(t, x->t); for (int e = 0; e < 4; e++) num(t, (double)x->r.c[e]);
            must(spoil || isfinite(x->t.c[0] + x->t.c[1] + x->t.c[2] + x->r.c[0] + x->r.c[3]), "a bone is nowhere", serpent_ACTS[i]);
        }
    }
    mem_close(m);
}

// ---- what the acts promise
static float off_way(const Pose *g, const Ats *row, V3 p) {                     // how far a place is from the line of those bones, over the floor
    float best = INFINITY; p.c[2] = 0.f;
    for (size_t i = 0; i + 1 < row->n; i++) {
        V3 a = g->p[row->p[i]].t, b = g->p[row->p[i + 1]].t; a.c[2] = b.c[2] = 0.f; const V3 d = sub(b, a);
        best = leastf(best, len(sub(p, add(a, mul(d, withinf(dot(sub(p, a), d) / mostf(dot(d, d), 1e-12f), 0.f, 1.f))))));
    }
    return best;
}
static void ways(Told *t) {
    Mem mem, *m = &mem; mem_open(m); const char *why = NULL; static const char *const SNAKES[] = {"snake", "python", "viper", "rattler", "cobra"};
    for (size_t k = 0; k < 5; k++) {
        const RSerpent r = usual(m, SNAKES[k]); const Figure f = made(m, &r, t); const Ats row = serpent_row(m, &f.joints, "body"); const Pose rest = rig_stands(m, &f); const double whole = serpent_kind(r.kind)->long_;
        RSerpentAct a = act("slide"); a.travel = true; a.seconds = (RRealOpt){true, 2.}; const Clip *c = moved(m, &f, &a, &why); must(c != NULL, why ? why : "no clip", SNAKES[k]);
        // Each bone goes where one before it was: from side to side by itself it goes nowhere.
        float worst = 0.f;
        for (size_t i = 6; i < c->frames.n; i++) { const Pose was = rig_where(m, &f, c->frames.p[i - 1]), is = rig_where(m, &f, c->frames.p[i]); for (size_t j = 1; j + 2 < row.n; j++) worst = mostf(worst, off_way(&was, &row, is.p[row.p[j]].t)); }
        must(worst < (float)r.thick * .10f, "it slides to the side", SNAKES[k]); num(t, 1.);
        static const char *const FLOOR[] = {"slide", "idle", "coil", "strike", "dead"};
        for (size_t w = 0; w < 5; w++) {
            a = act(FLOOR[w]); c = moved(m, &f, &a, &why); must(c != NULL, why ? why : "no clip", FLOOR[w]);
            for (size_t i = 0; i < c->frames.n; i++) {
                const Pose g = rig_where(m, &f, c->frames.p[i]);
                for (size_t j = 0; j < row.n; j++) {
                    must(g.p[row.p[j]].t.c[2] > rest.p[row.p[j]].t.c[2] * .55f - .1f * (float)r.thick, "a bone of it is under the floor", FLOOR[w]);
                    if (j) must(fabsf(len(sub(g.p[row.p[j]].t, g.p[row.p[j - 1]].t)) / len(sub(rest.p[row.p[j]].t, rest.p[row.p[j - 1]].t)) - 1.f) < .05f, "a bone of it is drawn out", FLOOR[w]);
                }
            }
        }
        // Wherever it strikes to, and dying of it, no bone of it is flung round between two frames: its neck once folded and rolled over.
        static const double AIM[5][3] = {{0., -.25, .1}, {.12, -.25, .1}, {-.15, -.2, .05}, {0., -.2, .25}, {.05, -.35, .02}};
        for (int q = 0; q < 6; q++) {
            a = act(q < 5 ? "strike" : "dead"); if (q < 5) a.to = there(m, AIM[q][0] * whole, AIM[q][1] * whole, AIM[q][2] * whole);
            c = moved(m, &f, &a, &why); must(c != NULL, why ? why : "no clip", SNAKES[k]);
            for (size_t i = 1; i < c->frames.n; i++) for (size_t j = 0; j < row.n; j++) must(quat_degrees(quat_mul(quat_inv(c->frames.p[i - 1].p[row.p[j]].r), c->frames.p[i].p[row.p[j]].r)) < 45.f, "a bone is flung round in one frame", q < 5 ? "strike" : "dead");
        }
        const V3 to = v3(0.f, -.14f * (float)whole, .1f * (float)whole); a = act("strike"); a.to = there(m, 0., -.14 * whole, .1 * whole); c = moved(m, &f, &a, &why); must(c && c->events.n == 1, "a strike does not tell when it hits", SNAKES[k]);
        const Pose g = rig_where(m, &f, c->frames.p[(size_t)(c->events.p[0].t * 30.f + .5f)]); must(!c->notes.n, c->notes.n ? c->notes.p[0] : "", SNAKES[k]); must(len(sub(g.p[rig_joint(&f, "head")].t, to)) < (float)r.thick * 3.f, "it strikes past it", SNAKES[k]);
    }
    const RSerpent r = usual(m, "tentacle"); const Figure f = made(m, &r, t); const Ats row = serpent_row(m, &f.joints, "body"); const Pose rest = rig_stands(m, &f);
    static const double TO[4][3] = {{.5, -.6, .7}, {-.7, 0., .5}, {0., .8, .9}, {.2, -.3, 1.}};
    for (int k = 0; k < 4; k++) {
        const V3 to = v3((float)TO[k][0], (float)TO[k][1], (float)TO[k][2]); float best = INFINITY; RSerpentAct a = act("reach"); a.to = there(m, TO[k][0], TO[k][1], TO[k][2]); a.hold = .5;
        const Clip *c = moved(m, &f, &a, &why); must(c != NULL, why ? why : "no clip", "reach");
        for (size_t i = 0; i < c->frames.n; i++) best = leastf(best, len(sub(rig_where(m, &f, c->frames.p[i]).p[row.p[row.n - 1]].t, to)));
        must(best < .12f, "its tip never gets there", "reach");
        // A post of 9 cm: at the end no bone's middle is in it, and a third of them are at it.
        a = act("wrap"); a.to = there(m, TO[k][0] * .6, TO[k][1] * .6, .8); a.r = (RRealOpt){true, .09}; a.hold = .3; c = moved(m, &f, &a, &why); must(c != NULL, why ? why : "no clip", "wrap");
        const Pose g = rig_where(m, &f, c->frames.p[c->frames.n - 1]); size_t at = 0;
        for (size_t j = 0; j < row.n; j++) { const V3 p = g.p[row.p[j]].t; const float away = hypotf(p.c[0] - to.c[0] * .6f, p.c[1] - to.c[1] * .6f); must(away > .085f, "it goes through the post", "wrap"); at += away < .24f; }
        must(at >= row.n / 3, "it is not wound round", "wrap"); num(t, 1.);
        must(fabsf(len(sub(g.p[row.p[3]].t, g.p[row.p[2]].t)) - len(sub(rest.p[row.p[3]].t, rest.p[row.p[2]].t))) < .01f, "a bone of it is drawn out", "wrap");
    }
    mem_close(m);
}

typedef struct { Told t; size_t from, step; } Work;
static void *some(void *of) { Work *w = of; for (size_t i = w->from; i < SERPENT_KINDS; i += w->step) if (serpent_KINDS[i].form != SERPENT_ROW) one(&w->t, 7u + (uint32_t)i * 31u, serpent_KINDS[i].name); return NULL; }
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "test all <threads> | ways 1 | bad <n>\n"); return 2; }
    const size_t n = (size_t)atoi(argv[2]); Told t = {.sum = 14695981039346656037u};
    if (!strcmp(argv[1], "ways")) ways(&t);
    else if (!strcmp(argv[1], "bad")) { spoil = true; for (size_t i = 0; i < n; i++) if (serpent_KINDS[i % SERPENT_KINDS].form != SERPENT_ROW) one(&t, (uint32_t)i * 977u + 5u, serpent_KINDS[i % SERPENT_KINDS].name); }
    else {
        pthread_t id[16]; Work w[16]; const size_t many = n < 1 ? 1 : n > 16 ? 16 : n;
        for (size_t i = 0; i < many; i++) { w[i] = (Work){{.sum = 14695981039346656037u}, i, many}; if (pthread_create(&id[i], NULL, some, &w[i])) return 1; }
        for (size_t i = 0; i < many; i++) { pthread_join(id[i], NULL); t.pieces += w[i].t.pieces; t.points += w[i].t.points; t.clips += w[i].t.clips; t.refused += w[i].t.refused; put(&t, &w[i].t.sum, 8); }
    }
    printf("%zu pieces, %zu points, %zu clips, %zu refused, %016llx\n", t.pieces, t.points, t.clips, t.refused, (unsigned long long)t.sum);
    return 0;
}
