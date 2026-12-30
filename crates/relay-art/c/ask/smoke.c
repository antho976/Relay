// One smoke as it is in each picture: gone up round the things that stand in its way, where any do. The C of `risen` of src/render/draw.rs.
#include "ask/draw.h"
#include "effect/effect.h"
#include "other/blake3/blake3.h"
#include <float.h>

/// As often as the smoke itself is worked out: a hand that skips a place leaves smoke standing there.
#define OFTEN 30.f

/// Where nothing is kept, each smoke is made anew.
static void unsigned_(void *of, const void *bytes, size_t n, uint8_t key[32]) { (void)of; (void)bytes; (void)n; memset(key, 0, 32); }
static bool never_had(void *of, const uint8_t key[32], Mem *mem, Cloud *out) { (void)of; (void)key; (void)mem; (void)out; return false; }
static void let_go(void *of, const uint8_t key[32], const Cloud *c) { (void)of; (void)key; (void)c; }
static const PlumeKeep NO_KEEP = {.sign = unsigned_, .had = never_had, .put = let_go};

/// What it goes by in every picture: `r`, how far the subject reaches.
typedef struct { const DrawSet *all; const SmokeAsk *s; float r; Flags any; const Plume *plume; V3 room[2]; } Rise;
/// A moment it is told where all is: a step of its air, the picture's or one between two, and whether it is seen then.
typedef struct { size_t step; DrawCell cell; bool shown; V3 at; float size; uint8_t key[32]; float roofs[PLUME_WIDTHS]; Flags meets; const char *why; } Told;
LIST(Told, Tolds);
typedef struct { const Rise *of; DrawCell now, was; } Stood;

static bool place_(Mem *m, const Rise *o, const DrawCell *c, V3 *at, float *size, const char **why) {
    DrawReach own;
    if (!draw_placed(m, o->all, &o->s->from, c, at, &own, why)) return false;
    *size = mostf(mood_high(o->s, own.is ? leastf(own.r, o->r) : o->r), 1e-6f);
    return true;
}
/// Whole things that come into its box, as it has them: of all of them, or of those of `some`.
static bool near_(Mem *m, const Rise *o, const DrawCell *c, const Flags *some, Tri3s *out, const char **why) {
    V3 at;
    float size;
    *out = (Tri3s){0};
    if (!place_(m, o, c, &at, &size, why)) return false;
    for (size_t i = 0; i < o->all->n; i++) {
        const Given *g = &o->all->given[i];
        if (some && !AT(*some, i)) continue;
        Mem own;
        mem_open(&own);
        bool made;
        Mesh a = draw_mesh(&own, g, o->all->clips[i], c, &made);
        Xf xf = draw_place(g, c), twin = xf_none();
        // Of a crowd the one that stands nearest, where it stands: its shape alone lies in the middle of the place, where nothing is.
        float far = 0.f;
        for (size_t k = 0; k < g->many.n; k++) {
            Xf t;
            for (int r = 0; r < 3; r++) for (int e = 0; e < 4; e++) t.m[r][e] = (double)g->many.p[k].xf.m[r][e];
            float d = len(sub(xf_point(&xf, xf_point(&t, v3(0.f, 0.f, 0.f))), at));
            if (k == 0 || rank(d) < rank(far)) { far = d; twin = t; }
        }
        V3s points = {0};
        for (size_t k = 0; k < a.at.n; k++) PUSH(&own, points, mul(sub(xf_point(&xf, g->many.n ? xf_point(&twin, a.at.p[k]) : a.at.p[k]), at), 1.f / size));
        for (size_t k = 0; k + 3 <= a.corners.n; k += 3) PUSH(m, *out, (Tri3){{AT(points, a.corners.p[k]), AT(points, a.corners.p[k + 1]), AT(points, a.corners.p[k + 2])}});
        mem_close(&own);
    }
    return true;
}
static Tri3s now_(void *of, Mem *m) { const Stood *s = of; Tri3s t; const char *why; return near_(m, s->of, &s->now, &s->of->any, &t, &why) ? t : (Tri3s){0}; }
static Tri3s was_(void *of, Mem *m) { const Stood *s = of; Tri3s t; const char *why; return near_(m, s->of, &s->was, &s->of->any, &t, &why) ? t : (Tri3s){0}; }

/// Of all of them those that come into it. What it goes off in is no wall round it, where that is smaller than itself: a drum that blows up
/// would keep all of its fire within.
static Flags meets(Mem *m, const Rise *o, const Tri3s *t) {
    Flags out = {0};
    size_t from = 0;
    for (size_t i = 0; i < o->all->n; i++) {
        size_t n = o->all->given[i].model->mesh.corners.n / 3;
        const V3 *p = SPAN(*t, from, n)->p;
        bool in = true;
        from += n;
        for (int k = 0; k < 3; k++) {
            bool over = false, under = false;
            for (size_t j = 0; j < n * 3; j++) { over |= p[j].c[k] > o->room[0].c[k]; under |= p[j].c[k] < o->room[1].c[k]; }
            in &= over && under;
        }
        if (in && o->s->round.is) {
            Box3 b = draw_box(p, n * 3);
            bool round = len(sub(b.hi, b.lo)) < .6f;
            for (int k = 0; k < 3; k++) round &= b.lo.c[k] < .01f && b.hi.c[k] > -.01f;
            in = !round;
        }
        PUSH(m, out, in);
    }
    return out;
}
typedef struct { Mem *m; const Rise *rise; Tolds *when; unsigned threads; } Look_;
static void looked(void *of, size_t from, size_t to) {
    const Look_ *l = of;
    for (size_t i = from; i < to; i++) {
        Told *w = &AT(*l->when, i);
        Mem own;
        mem_open(&own);
        Tri3s tris = {0};
        blake3_hasher key;
        blake3_hasher_init(&key);
        if (l->rise->s->solid && near_(&own, l->rise, &w->cell, NULL, &tris, &w->why)) {
            bool some = false;
            w->meets = meets(l->m, l->rise, &tris);
            for (size_t k = 0; k < w->meets.n; k++) some |= w->meets.p[k];
            blake3_hasher_update(&key, tris.p, tris.n * sizeof *tris.p);
            if (w->shown && some) plume_roofs(l->rise->plume, tris, l->threads, w->roofs);
        } else if (w->why) w->why = ask_say(l->m, "%s", w->why);      // said in what is gone before it is read
        blake3_hasher_finalize(&key, w->key, sizeof w->key);
        mem_close(&own);
    }
}
/// The moments it is told where all is: each picture's, and where anything goes about, moments between them that are farther apart, and
/// those of nearly a second before: what went through it then is seen in it now.
static Tolds moments(Mem *m, const Rise *o, const DrawCell *cells, const PlumeSteps *some) {
    Tolds all = {0}, out = {0};
    bool lively = false;
    for (size_t i = 0; i < o->all->n; i++) lively |= o->all->clips[i] >= 0 || draw_goes(&o->all->given[i]);
    for (size_t i = 0; i < some->n; i++) {
        const DrawCell *c = &cells[some->p[i]];
        size_t step = 0, least_ = 0, from = all.n;
        float past = .8f;
        mood_step(o->s, c->time, &step);
        if (all.n) { const Told *w = &AT(all, all.n - 1); least_ = w->step; past = mostf(cell_now(c) - cell_now(&w->cell), 0.f); }
        else { mood_step(o->s, c->time - .8f, &least_); if (least_ > step) least_ = step; }
        float n = withinf(roundf(past * OFTEN), 1.f, 60.f);
        for (uint32_t k = 1; lively && k < (uint32_t)n; k++) {
            Told w = {.cell = cell_at(c, -past * (float)k / n)};
            mood_step(o->s, cell_now(&w.cell), &w.step);
            if (w.step <= least_) break;
            PUSH(m, all, w);
        }
        for (size_t a = from, b = all.n; a + 1 < b; a++) { b--; Told t = AT(all, a); AT(all, a) = AT(all, b); AT(all, b) = t; }
        PUSH(m, all, (Told){.step = step, .cell = *c, .shown = true});
    }
    for (size_t i = 0; i < all.n; i++) {
        Told *w = &all.p[i];
        if (out.n && out.p[out.n - 1].step == w->step) { out.p[out.n - 1].cell = w->cell; out.p[out.n - 1].shown |= w->shown; }
        else PUSH(m, out, *w);
    }
    return out;
}
static bool stands_of(Mem *m, Rise *o, Plume *plume, Tolds *when, unsigned threads, PlumeStands *out, const char **why) {
    Look_ l = {m, o, when, threads};
    share(when->n, 1, threads, looked, &l);
    float roofs[PLUME_WIDTHS] = {0};
    bool any = false;
    SIZED(m, o->any, o->all->n);
    FILL(o->any, false);
    for (size_t i = 0; i < when->n; i++) {
        const Told *w = &when->p[i];
        if (w->why) { *why = w->why; return false; }
        for (size_t k = 0; k < w->meets.n; k++) { AT(o->any, k) |= w->meets.p[k]; any |= w->meets.p[k]; }
        for (int k = 0; k < PLUME_WIDTHS && w->shown; k++) roofs[k] = mostf(roofs[k], w->roofs[k]);
    }
    // One box for all of it, as wide as what is above lets it be the whole time.
    if (any) *plume = plume_under(plume, roofs);
    // Things are where they are in a picture from just after the one before it.
    size_t next = 0;
    bool went = false;
    for (size_t i = 0; i < when->n; i++) {
        const Told *w = &when->p[i], *b = i ? &when->p[i - 1] : w;
        float steps = i ? (float)(w->step - b->step) : 1.f;
        V3 drift = i ? mul(sub(w->at, b->at), 1.f / (steps * w->size)) : v3(0.f, 0.f, 0.f);
        bool stood = i == 0 || !memcmp(b->key, w->key, sizeof w->key), moves = !stood || NOT_ALIKE(drift);
        if ((i == 0 && any) || moves || went) {
            LIST(Stood, Stoods);
            Stoods one = {0};
            PlumeStand s = {.from = next, .tris = now_, .was = !stood && o->s->solid ? was_ : NULL, .steps = steps, .drift = drift};
            blake3_hasher key;
            blake3_hasher_init(&key);
            blake3_hasher_update(&key, w->key, sizeof w->key);
            for (size_t k = 0; k < o->any.n; k++) { uint8_t is = o->any.p[k]; blake3_hasher_update(&key, &is, 1); }
            blake3_hasher_finalize(&key, s.key, sizeof s.key);
            PUSH(m, one, (Stood){o, w->cell, b->cell});
            s.of = one.p;
            PUSH(m, *out, s);
        }
        next = w->step + 1;
        went = moves;
    }
    return true;
}
bool draw_risen(Mem *m, const DrawSet *all, const SmokeAsk *s, const DrawCell *cells, size_t n, float r, float open, const Ask *ask, Clouds *out, bool *lost, const char **why) {
    unsigned threads = all->kit->threads;
    PlumeSteps left = {0};
    *out = (Clouds){0};
    *lost = false;
    SIZED(m, *out, n);
    for (size_t i = 0; i < n; i++) PUSH(m, left, i);
    // A film is one smoke from its first picture to its last; of a sheet each way round is one of its own.
    while (left.n) {
        PlumeSteps some = {0}, rest = {0}, steps = {0};
        const DrawCell *first = &cells[left.p[0]];
        for (size_t i = 0; i < left.n; i++) {
            const DrawCell *c = &cells[left.p[i]];
            if ((ask->has_video || c->turn == first->turn) && mood_lap(s, c->time) == mood_lap(s, first->time)) PUSH(m, some, left.p[i]); else PUSH(m, rest, left.p[i]);
        }
        left = rest;
        Plume plume;
        size_t late = 0, soon = 0;
        if (!mood_plume(s, ask->draft ? .5f : 1.f, &plume)) { *why = ask_say(m, "no smoke is called %s", s->kind); return false; }
        mood_step(s, 10.f, &late);
        mood_step(s, 0.f, &soon);
        plume.shutter = open * (s->round.is ? 30.f * effect_usual((Text){s->kind, strlen(s->kind)}).pace * s->pace : (float)(late - soon) / 10.f);
        Rise *o = mem_grow(m, NULL, &(size_t){0}, 1, sizeof *o);
        *o = (Rise){.all = all, .s = s, .r = r};
        Tolds when = moments(m, o, cells, &some);
        // Its box is as wide as what it comes from goes about in the time its smoke takes to go up, or nearly.
        float lo[2] = {FLT_MAX, FLT_MAX}, hi[2] = {-FLT_MAX, -FLT_MAX};
        for (size_t i = 0; i < when.n; i++) {
            Told *w = &when.p[i];
            if (!place_(m, o, &w->cell, &w->at, &w->size, why)) return false;
            for (int k = 0; k < 2; k++) { float v = w->at.c[k] / w->size; lo[k] = leastf(lo[k], v); hi[k] = mostf(hi[k], v); }
        }
        float far = mostf(mostf(0.f, hi[0] - lo[0]), hi[1] - lo[1]);
        size_t more = place((double)ceilf(far * plume_high(&plume) * 1.6f / 16.f));
        plume = plume_wider(&plume, more < 4 ? more : 4);
        Plume wide_ = plume;
        o->plume = &wide_;
        plume_room(&wide_, o->room);
        PlumeStands stands = {0};
        if ((s->solid || far > 0.f) && !stands_of(m, o, &plume, &when, threads, &stands, why)) return false;
        for (size_t i = 0; i < some.n; i++) {
            size_t x = 0, k = steps.n;
            mood_step(s, cells[some.p[i]].time, &x);
            while (k > 0 && steps.p[k - 1] > x) k--;
            if (k > 0 && steps.p[k - 1] == x) continue;
            PUSH(m, steps, x);
            for (size_t j = steps.n - 1; j > k; j--) steps.p[j] = steps.p[j - 1];
            steps.p[k] = x;
        }
        Clouds made = plume_at(m, &plume, steps, stands, threads, all->kit->keep ? all->kit->keep : &NO_KEEP);
        // What reached the sides of its box thins out before them, or the box would be seen.
        for (size_t k = 0; k < made.n; k++) { Cloud c; *lost |= made.p[k].lost; if (cloud_softened(m, &made.p[k], s->comes, &c)) made.p[k] = c; }
        for (size_t i = 0; i < some.n; i++) {
            size_t x = 0, k = 0;
            mood_step(s, cells[some.p[i]].time, &x);
            while (AT(steps, k) != x) k++;
            AT(*out, some.p[i]) = AT(made, k);
        }
    }
    return true;
}
