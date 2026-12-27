// The air, what stands in its way, smoke and fire by themselves: small ones, so that the slow checkers get through, and spoilt ones.
// run: air
// run: walls
// run: smoke
// run: fire
// run: spoilt
// threads: air
// threads: walls
// threads: smoke
// threads: fire
#include <stdio.h>
#include "fluid/fluid.h"

static uint64_t sum = 1469598103934665603u;
static size_t many, bad;
static void more(const void *p, size_t n) { const uint8_t *b = p; for (size_t i = 0; i < n; i++) sum = (sum ^ b[i]) * 1099511628211u; }
/// Numbers go into the sum, and one that is none is bad unless it was asked for.
static bool spoilt;
static void floats(const float *p, size_t n) {
    many += n;
    for (size_t i = 0; i < n; i++) { if (!isfinite(p[i])) { bad += !spoilt; continue; } more(p + i, 4); }
}
static uint32_t seed = 1;
static float any(float lo, float hi) { return lo + (hi - lo) * (float)(strewn(seed++) >> 8) / 16777216.f; }
static V3 any3(float lo, float hi) { float x = any(lo, hi), y = any(lo, hi); return v3(x, y, any(lo, hi)); }

static void block(Mem *m, Tri3s *out, V3 lo, V3 hi) {
    static const uint8_t t[12][3] = {{0, 2, 3}, {0, 3, 1}, {4, 5, 7}, {4, 7, 6}, {0, 1, 5}, {0, 5, 4}, {2, 6, 7}, {2, 7, 3}, {0, 4, 6}, {0, 6, 2}, {1, 3, 7}, {1, 7, 5}};
    for (int i = 0; i < 12; i++) {
        Tri3 a;
        for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++) a.p[c].c[k] = t[i][c] >> k & 1 ? hi.c[k] : lo.c[k];
        PUSH(m, *out, a);
    }
}
static const unsigned THREADS = 4;

static void air(void) {
    for (int go = 0; go < 6; go++) {
        Mem m;
        mem_open(&m);
        size_t n[3] = {go & 1 ? 16 : 11, 16, go & 1 ? 24 : 9};
        Flow *f = flow_new(&m, n, go & 2, THREADS);
        for (size_t i = 0; i < f->v.n; i++) for (int k = 0; k < 4; k++) AT(f->v, i).c[k] = any(-1.f, 1.5f);
        if (go > 1) {
            Tri3s t = {0};
            block(&m, &t, v3(3.f, 4.f, 3.5f), v3(9.f, 9.f, 6.f));
            f->walls = walls_new(&m, f->n, go & 2, t, THREADS);
            Tri3s was = {0};
            block(&m, &was, v3(2.f, 4.f, 3.5f), v3(8.f, 9.f, 6.f));
            f->dragged = walls_dragged(&m, f->walls, was, t, 2.f);
        }
        PUSH(&m, f->swells, ((FlowSwell){v3(5.f, 5.f, 3.f), 2.f, 0.4f}));
        f->drift = v3(0.1f, 0.f, 0.f);
        for (int s = 0; s < 4; s++) flow_step(f, &(FlowPush){0.08f, 0.05f, 0.02f, 0.01f, {{0.1f, 0.f, 0.f}}});
        floats(f->v.p->c, f->v.n * 4);
        mem_close(&m);
    }
}
static void walls(void) {
    for (int go = 0; go < 12; go++) {
        Mem m;
        mem_open(&m);
        size_t n[3] = {16, 12, 14 + (size_t)go};
        Tri3s t = {0};
        for (int i = 0; i < 3; i++) { V3 at = any3(-2.f, 14.f); block(&m, &t, at, add(at, any3(0.01f, 8.f))); }
        for (int i = 0; i < 9; i++) PUSH(&m, t, ((Tri3){{any3(-4.f, 20.f), any3(-4.f, 20.f), any3(-4.f, 20.f)}}));
        if (spoilt) {
            PUSH(&m, t, ((Tri3){{v3(NAN, 0.f, 0.f), v3(1.f, 1.f, 1.f), v3(2.f, 0.f, 1.f)}}));
            PUSH(&m, t, ((Tri3){{v3(INFINITY, 0.f, 0.f), v3(1.f, 1.f, 1.f), v3(2.f, 0.f, 1.f)}}));
            PUSH(&m, t, ((Tri3){{v3(1e30f, 0.f, 0.f), v3(-1e30f, 1.f, 1.f), v3(2.f, 1e30f, 1.f)}}));
            PUSH(&m, t, ((Tri3){{v3(3.f, 3.f, 3.f), v3(3.f, 3.f, 3.f), v3(3.f, 3.f, 3.f)}}));
        }
        const Walls *w = walls_new(&m, n, go & 1, t, THREADS);
        if (!w) { mem_close(&m); continue; }
        for (size_t g = 0; g < w->gates; g++) floats(w->gate[g].over.p, w->gate[g].over.n);
        floats(w->free.p, w->free.n);
        more(w->near.p, w->near.n);
        Cell4s v = {0};
        SIZED(&m, v, n[0] * n[1] * n[2]);
        for (size_t i = 0; i < v.n; i++) for (int k = 0; k < 4; k++) AT(v, i).c[k] = any(-1.f, 1.f);
        AirLook l = air_look(v, n);
        for (int i = 0; i < 400; i++) {
            V3 a = any3(-3.f, 18.f), b = any3(-3.f, 18.f), o = {{0}};
            if (spoilt && i % 9 == 0) a.c[i % 3] = i % 2 ? NAN : i % 4 ? 1e30f : -INFINITY;
            floats(walls_look(w, &l, a).c, 4);
            floats(walls_until(w, a, b).c, 3);
            floats(walls_along(w, a, b).c, 3);
            floats(walls_out(w, a).c, 3);
            if (i % 40 == 0 && walls_free(w, a, 0.35f, &o)) floats(o.c, 3);
        }
        many += walls_bytes(w) & 1;
        mem_close(&m);
    }
}

static bool to(void *of, V3 at, V3 went, float much, size_t *i, int64_t v[3]) {
    (void)of;
    if (!(at.c[2] >= 0.f && at.c[2] < 1.f)) return false;
    *i = (size_t)(at.c[2] * 16.f);
    for (int k = 0; k < 3; k++) v[k] = isfinite(went.c[k]) ? (int64_t)(withinf(went.c[k] * much, -9.f, 9.f) * 65536.f) : 0;
    return true;
}
static void seen(void *of, size_t i, const Cloud *c, const PlumeMoved *moved) {
    (void)of;
    (void)i;
    floats(c->thick.p, c->thick.n);
    floats(c->heat.p, c->heat.n);
    floats(c->blocks.p, c->blocks.n);
    Mem m;
    mem_open(&m);
    Cloud soft;
    if (cloud_softened(&m, c, 0.3f, &soft)) floats(soft.thick.p, soft.thick.n);
    for (int k = 0; k < 50; k++) { V3 p = any3(-2.f, 40.f); float x[2] = {cloud_at(c, p), cloud_hot(c, p)}; floats(x, 2); }
    Sum3s s = plume_sums(&m, moved, 16, to, NULL);
    more(s.p, s.n * sizeof *s.p);
    mem_close(&m);
}
static Tri3s bar(void *of, Mem *m) { Tri3s t = {0}; block(m, &t, v3(-0.3f + *(float *)of, -0.1f, 0.25f), v3(0.2f, 0.1f, 0.4f)); return t; }
static Tri3s none(void *of, Mem *m) { (void)of; (void)m; return (Tri3s){0}; }
static Tri3s broken(void *of, Mem *m) { (void)of; Tri3s t = {0}; PUSH(m, t, ((Tri3){{v3(NAN, 0.f, 0.f), v3(0.f, 1.f, INFINITY), v3(0.f, 0.f, 0.f)}})); return t; }
static Text word(const char *w) { return (Text){w, strlen(w)}; }

// Keeps what it was given in one place, as a cache would.
typedef struct { Mem *m; uint8_t key[8][32]; Cloud c[8]; size_t n, asked; } Shelf;
static void sign(void *of, const void *p, size_t n, uint8_t key[32]) { (void)of; uint64_t h = 7; const uint8_t *b = p; for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211u; memset(key, 0, 32); memcpy(key, &h, 8); }
static bool had(void *of, const uint8_t key[32], Mem *m, Cloud *out) { Shelf *s = of; s->asked++; for (size_t i = 0; i < s->n; i++) if (!memcmp(SPOT(s->key, i), key, 32)) { *out = cloud_copy(m, &SPOT(s->c, i)); return true; } return false; }
static void put(void *of, const uint8_t key[32], const Cloud *c) { Shelf *s = of; memcpy(SPOT(s->key, s->n), key, 32); SPOT(s->c, s->n) = cloud_copy(s->m, c); s->n++; }
static void put_disk(void *of, const uint8_t key[32], const Cloud *c, double seconds) { (void)of; (void)key; (void)c; bad += !(seconds >= 0.); }

static void smoke(void) {
    static float zero = 0.f, some = -0.05f;
    size_t steps[] = {0, 2, 7, 14};
    Mem m;
    mem_open(&m);
    for (int i = 0; i <= PLUME_KINDS; i++) {
        Plume p;
        if (!plume_named(word(i < PLUME_KINDS ? plume_kinds[i] : "blast"), &p)) { bad++; continue; }
        for (int k = 0; k < 3; k++) p.n[k] = k == 2 ? 24 : 16;
        p.from = mostf(p.from * 0.3f, 0.8f);
        p.fine = 1 + (size_t)i % 2;
        p.points = 5000;
        p.clumps[1] = 5.f;
        p.shutter = i % 3 == 0 ? 2.f : 0.f;
        PlumeStand s[2] = {{.from = 0, .of = &zero, .tris = i % 2 ? none : bar}, {.from = 6, .of = &some, .tris = bar, .was = bar, .steps = 2.f, .drift = v3(0.01f, 0.f, 0.f)}};
        plume_blow(&p, (PlumeSteps){steps, 4, 4}, (PlumeStands){s, 2, 2}, THREADS, seen, NULL);
        Tri3s over = {0};
        block(&m, &over, v3(-9.f, -9.f, 0.3f), v3(9.f, 9.f, 0.4f));
        float roofs[PLUME_WIDTHS];
        plume_roofs(&p, over, THREADS, roofs);
        floats(roofs, PLUME_WIDTHS);
        Plume low = plume_under(&p, roofs);
        Text t = plume_told(&m, &low);
        more(t.p, t.n);
    }
    // Made once and kept.
    Plume p;
    plume_named(word("smoke"), &p);
    p.n[0] = p.n[1] = p.n[2] = 16;
    p.points = 2000;
    p.from = 2.f;
    Shelf shelf = {.m = &m};
    PlumeKeep keep = {&shelf, sign, had, put, had, put_disk};
    for (int go = 0; go < 2; go++) for (size_t n = 1; n < 4; n += 2) {
        Clouds c = plume_at(&m, &p, (PlumeSteps){steps + 1, n, n}, (PlumeStands){0}, THREADS, &keep);
        bad += c.n != n;
        for (size_t i = 0; i < c.n; i++) floats(AT(c, i).thick.p, AT(c, i).thick.n);
    }
    bad += shelf.n != 4;             // one alone, then all three of a film; and nothing the second time
    mem_close(&m);
}
static void film(void *of, size_t i, BurnSeens s) { (void)of; (void)i; floats(s.p->c, s.n * 6); }
static void fire(void) {
    size_t steps[] = {0, 3, 12}, size[2] = {20, 30};
    Burn b = {.base = 0.25f, .slim = 0.12f, .side = 0.5f, .high = 0.9f, .low = 0.1f, .churn = 1.f, .cells = 16.f, .burns = 20.f, .seed = 3};
    burn_looks(&b, (PlumeSteps){steps, 3, 3}, (float[2]){-0.5f, -0.1f}, (float[2]){1.f, 1.1f}, size, THREADS, film, NULL);
}
static void broken_ones(void) {
    static float zero = 0.f;
    spoilt = true;
    walls();
    size_t steps[] = {0, 1, 9}, back[] = {5, 1, 2};
    const char *words[] = {"", "smok", "smokee", "\xff"};
    Plume p;
    for (int i = 0; i < 4; i++) bad += plume_named(word(words[i]), &p);
    for (int i = 0; i < 22; i++) {
        plume_named(word(i % 2 ? "blast" : "magic"), &p);
        p.n[0] = p.n[1] = p.n[2] = 12;
        p.points = i == 0 ? 0 : 3000;
        p.from = i == 1 ? 0.f : i == 2 ? NAN : i == 3 ? 1e30f : 2.f;
        if (i == 4) p.wind = v3(NAN, 1e30f, -INFINITY);
        if (i == 5) p.stir = INFINITY;
        if (i == 6) p.stirs = 0.f;
        if (i == 7) p.thins[0] = p.thins[1] = 0.f;
        if (i == 8) p.shutter = 1e30f;
        if (i == 9) p.shutter = NAN;
        if (i == 10) p.full = 0;
        if (i == 11) p.bursts = 1;
        if (i == 12) p.clumps[0] = 1e-30f, p.clumps[1] = 1.f;
        if (i == 13) p.throws = 1e30f;
        if (i == 14) p.cools = 1e-30f;
        if (i == 15) p.tall = -5.f;
        if (i == 16) p.n[2] = 1, p.n[0] = 4;
        if (i == 17) p.stray = NAN;
        if (i == 18) p.burst = 1;
        if (i == 19) p.burst = 0;
        if (i == 20) p.burns = false, p.cools = 5.f;
        PlumeStand s[2] = {{.from = 1, .of = &zero, .tris = broken, .was = bar, .steps = 0.f}, {.from = 3, .of = &zero, .tris = bar, .was = none, .drift = v3(NAN, 0.f, 1e30f)}};
        plume_blow(&p, i == 21 ? (PlumeSteps){back, 3, 3} : (PlumeSteps){steps, 3, 3}, i % 3 && i != 16 ? (PlumeStands){s, 2, 2} : (PlumeStands){0}, THREADS, seen, NULL);
        plume_blow(&p, (PlumeSteps){0}, (PlumeStands){0}, 1, seen, NULL);
        float roofs[PLUME_WIDTHS];
        plume_roofs(&p, (Tri3s){0}, 1, roofs);
        p = plume_under(&p, roofs);
    }
    Mem m;
    mem_open(&m);
    Cloud none_ = {0}, out;
    cloud_blocked(&m, &none_);
    bad += cloud_at(&none_, v3(0.f, 0.f, 0.f)) != 0.f || cloud_hot(&none_, v3(NAN, 0.f, 0.f)) != 0.f;
    cloud_softened(&m, &none_, 1.f, &out);
    mem_close(&m);
    size_t size[2] = {9, 7}, no[2] = {0, 0};
    for (int i = 0; i < 6; i++) {
        Burn b = {.base = i == 0 ? 0.f : 0.25f, .slim = i == 1 ? 0.f : 0.2f, .side = 0.5f, .high = 0.9f, .low = i == 2 ? 0.f : 0.1f, .churn = i == 3 ? NAN : 1.f, .cells = 12.f, .burns = i == 4 ? 0.f : 20.f, .seed = 3};
        burn_looks(&b, (PlumeSteps){steps, 3, 3}, (float[2]){-0.5f, i == 5 ? NAN : -0.1f}, (float[2]){1.f, 1.1f}, size, THREADS, film, NULL);
        if (!i) burn_looks(&b, (PlumeSteps){steps, 1, 1}, (float[2]){0.f, 0.f}, (float[2]){1.f, 1.f}, no, THREADS, film, NULL);
    }
}

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "air")) air();
        else if (!strcmp(argv[i], "walls")) walls();
        else if (!strcmp(argv[i], "smoke")) smoke();
        else if (!strcmp(argv[i], "fire")) fire();
        else if (!strcmp(argv[i], "spoilt")) broken_ones();
        else return 2;
    }
    printf("%zu numbers, %zu bad, %016llx\n", many, bad, (unsigned long long)sum);
    return bad != 0;
}
