// What lives, to begin from, with no recipe round it (start/test.c).
//   test laid <n>                      every kind in every form as it is, at both ends of each slider, and n times with sliders anywhere: laid down, each number sound, its places told apart
//   test looked <threads> <from> <to>       those kinds made for a look alone, each form: one piece still
//   test skin <threads> <from> <to> <by>    those kinds made, each form as it is and with sliders anywhere: closed, one piece, each place at the skin; by: 1, or so many
//                                      times as coarse, for the checkers: then only that it is made and closed
//   test set <threads> <n>             n times one of them on another of them at a place of its: one piece
//   test larger                        a start brought to a size, moved and turned, is the same shape there
// All of them: skin 1 0 28 1, some ten minutes on four threads.
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include "make/make.h"
#include "make/in.h"
#include "start/start.h"

static uint32_t dice = 7;
static uint32_t die(uint32_t n) { dice = dice * 1664525u + 1013904223u; return (dice >> 8) % n; }
static double part(void) { return (double)die(10001) / 10000.; }
static int bad = 0;
static char what[400];
static void amiss(const char *why) { printf("%s: %s\n", what, why); bad++; }
static bool finite3(D3 p) { return isfinite(p.c[0]) && isfinite(p.c[1]) && isfinite(p.c[2]); }
static void told(const StartAsk *a) {
    size_t n = (size_t)snprintf(what, sizeof what, "%s %s", a->kind->name, a->kind->forms[0] ? a->kind->forms[a->form] : "");
    for (size_t i = 0; i < START_SLIDERS && a->kind->sliders[i].name; i++) n += (size_t)snprintf(what + n, sizeof what - n, " %s=%g", a->kind->sliders[i].name, a->set[i]);
}
static StartAsk ask_of(const StartKind *k, size_t form) { StartAsk a = {.kind = k, .form = form}; start_usual(&a); return a; }
static void anywhere(StartAsk *a) { for (size_t i = 0; i < START_SLIDERS && a->kind->sliders[i].name; i++) { const StartSlider *s = &a->kind->sliders[i]; const double x = part(); a->set[i] = s->least + (s->most - s->least) * x; } }
static size_t forms_of(const StartKind *k) { size_t n = 0; while (n < START_FORMS && k->forms[n]) n++; return n ? n : 1; }

// ---- laid down
static size_t places = 0;
static void steps_sound(const RClay *c) {
    if (!(c->fine < 0.) || !isfinite(c->fine)) amiss("no fineness");
    for (size_t i = 0; i < c->steps.n; i++) {
        const RClayStep *s = &c->steps.p[i];
        bool good = isfinite(s->join.v) && isfinite(s->thick);
        for (size_t k = 0; k < s->at.n; k++) good &= finite3(s->at.p[k]);
        for (size_t k = 0; k < s->more.n; k++) good &= finite3(s->more.p[k]);
        for (size_t k = 0; k < s->ways.n; k++) good &= finite3(s->ways.p[k]) && fabs(dlen(s->ways.p[k]) - 1.) < 1e-6;
        for (size_t k = 0; k < s->by.n; k++) good &= finite3(s->by.p[k]) && s->by.p[k].c[0] > 0.;
        for (size_t k = 0; k < s->of.n; k++) if (s->of.p[k].is == R_SHAPE_LOFT) for (size_t j = 0; j < s->of.p[k].loft.loops.n; j++) for (size_t e = 0; e < s->of.p[k].loft.loops.p[j].n; e++) good &= finite3(s->of.p[k].loft.loops.p[j].p[e]);
        if (!good) { char t[80]; snprintf(t, sizeof t, "step %zu holds a number that is none", i); amiss(t); return; }
    }
}
static void laid(const StartAsk *a) {
    Mem m; StartWork w;
    mem_open(&m);
    told(a);
    if (!start_lay(&m, a, &w)) amiss(w.why ? w.why : "not laid, and no reason");
    else {
        steps_sound(&w.shape.solid->model->clay);
        if (a->kind->root && !start_place(&w.spots, a->kind->root)) amiss("its root is no place of it");
        for (size_t i = 0; i < w.spots.n; i++) {
            const StartSpot *p = &w.spots.p[i];
            if (!finite3(p->at) || !(p->r > 0.) || fabs(dlen(p->out) - 1.) > 1e-6 || fabs(dlen(p->front) - 1.) > 1e-6) { char t[120]; snprintf(t, sizeof t, "the place %s is none", p->name); amiss(t); }
            for (size_t k = 0; k < i; k++) if (!strcmp(w.spots.p[k].name, p->name)) { char t[120]; snprintf(t, sizeof t, "two places are called %s", p->name); amiss(t); }
            places++;
        }
    }
    mem_close(&m);
}
static size_t laid_all(int n) {
    const StartKind *k; size_t many = 0;
    for (size_t i = 0; (k = start_nth(i)); i++) for (size_t f = 0; f < forms_of(k); f++) {
        StartAsk a = ask_of(k, f);
        laid(&a); many++;
        for (size_t s = 0; s < START_SLIDERS && k->sliders[s].name; s++) for (int e = 0; e < 2; e++, many++) { StartAsk b = a; b.set[s] = e ? k->sliders[s].most : k->sliders[s].least; laid(&b); }
        for (int e = 0; e < n; e++, many++) { anywhere(&a); laid(&a); }
        // Found by each of its words.
        if (k->forms[0]) for (const char *p = k->forms[f]; p; p = strchr(p, '|')) { p += *p == '|'; told(&a); if (start_form(k, (Text){p, strcspn(p, "|")}) != f) amiss("a form is not found by its own word"); }
    }
    return many;
}

// ---- made
typedef struct { Mem m; MakeTool *tool; MakeNeeds needs; } Maker;
static void ready(Maker *k, unsigned threads) { mem_open(&k->m); k->tool = make_open(&(MakeSet){.threads = threads}); make_needs(&k->needs, k->tool, threads); }
static void done(Maker *k) { make_needs_done(&k->needs); make_close(k->tool); mem_close(&k->m); }
static uint32_t top(uint32_t *up, uint32_t i) { while (up[i] != i) i = up[i] = up[up[i]]; return i; }
/// Its skin as triangles; how many pieces it is in.
static bool made(Maker *k, const RShape *s, Mesh *out, size_t *pieces) {
    const Shape shape = make_shape(&k->m, s, &k->needs.kit); Mesh own;
    const Why why = shape_mesh(&k->m, &shape, &k->needs.by, &own);
    if (why) { amiss(why); return false; }
    *out = mesh_triangulate(&k->m, &own);
    size_t cap = 0; const size_t n = out->at.n; uint32_t *up = mem_grow(&k->m, NULL, &cap, n ? n : 1, sizeof *up);
    for (size_t i = 0; i < n; i++) up[i] = (uint32_t)i;
    int64_t turns = 0;
    for (size_t i = 0; i + 2 < out->corners.n; i += 3) for (size_t e = 0; e < 3; e++) { const uint32_t a = out->corners.p[i + e], b = out->corners.p[i + (e + 1) % 3]; turns += (int64_t)(a * 2654435761u ^ (a + 7u) * 40503u) - (int64_t)(b * 2654435761u ^ (b + 7u) * 40503u); up[top(up, a)] = top(up, b); }
    *pieces = 0;
    for (size_t i = 0; i < n; i++) *pieces += up[i] == i;
    if (turns) amiss("it is not closed");
    return out->corners.n > 0;
}
/// Where the smallest piece is.
static const char *crumb(Maker *k, const Mesh *s, size_t pieces) {
    const size_t n = s->at.n; size_t cap = 0, small = 0; uint32_t *up = mem_grow(&k->m, NULL, &cap, n, sizeof *up), *many = mem_grow(&k->m, NULL, (cap = 0, &cap), n, sizeof *many);
    for (size_t i = 0; i < n; i++) { up[i] = (uint32_t)i; many[i] = 0; }
    for (size_t i = 0; i + 2 < s->corners.n; i += 3) for (size_t e = 0; e < 2; e++) up[top(up, s->corners.p[i + e])] = top(up, s->corners.p[i + e + 1]);
    for (size_t i = 0; i < n; i++) many[top(up, (uint32_t)i)]++;
    while (small + 1 < n && !many[small]) small++;
    for (size_t i = 0; i < n; i++) if (many[i] && many[i] < many[small]) small = i;
    const V3 p = s->at.p[small]; char *o = mem_grow(&k->m, NULL, (cap = 0, &cap), 120, 1);
    snprintf(o, 120, "it is in %zu pieces, the smallest of %u points at %.4f %.4f %.4f", pieces, many[small], (double)p.c[0], (double)p.c[1], (double)p.c[2]);
    return o;
}
/// How far a place is from the skin.
static float off(Maker *k, const Mesh *s, V3 p) {
    Tri3s t = {0}; Near at = {0};
    for (size_t i = 0; i + 2 < s->corners.n; i += 3) PUSH(&k->m, t, (Tri3){{AT(s->at, AT(s->corners, i)), AT(s->at, AT(s->corners, i + 1)), AT(s->at, AT(s->corners, i + 2))}});
    const Bvh tree = bvh_new(&k->m, t, 1);
    return bvh_nearest(&tree, p, 1e9f, &at) ? at.d : 1e9f;
}
static size_t points = 0;
static float worst = 0.f;
static void skinned(const StartAsk *a, unsigned threads, double by) {
    Maker k; StartWork w; Mesh s; size_t pieces = 0;
    ready(&k, threads); told(a);
    if (!start_lay(&k.m, a, &w)) amiss(w.why);
    else if (w.shape.solid->model->clay.fine *= by, made(&k, &w.shape, &s, &pieces)) {
        points += s.at.n;
        if (by > 1.) { done(&k); return; }
        if (pieces != 1) amiss(crumb(&k, &s, pieces));
        V3 lo = s.at.p[0], hi = lo;
        for (size_t i = 0; i < s.at.n; i++) for (int c = 0; c < 3; c++) { lo.c[c] = leastf(lo.c[c], s.at.p[i].c[c]); hi.c[c] = mostf(hi.c[c], s.at.p[i].c[c]); }
        const float all = len(sub(hi, lo));
        for (size_t i = 0; i < w.spots.n; i++) {
            const StartSpot *p = &w.spots.p[i]; const float d = off(&k, &s, v3((float)p->at.c[0], (float)p->at.c[1], (float)p->at.c[2])), may = 1.2f * (float)p->r + .02f * all;
            worst = mostf(worst, d / all);
            if (d > may) { char t[160]; snprintf(t, sizeof t, "the place %s is %.4f m off the skin of a thing %.3f m large", p->name, (double)d, (double)all); amiss(t); }
        }
    }
    done(&k);
}
/// For a look alone, however small: no twig and no beak falls to crumbs.
static void looked_at(const StartAsk *a, unsigned threads) {
    Maker k; StartWork w; Mesh s; size_t pieces = 0;
    ready(&k, threads); told(a);
    k.needs.by.look = -1.f / 60.f;
    if (start_lay(&k.m, a, &w) && made(&k, &w.shape, &s, &pieces) && pieces != 1) amiss(crumb(&k, &s, pieces));
    points += s.at.n;
    done(&k);
}
/// A part put where another has a place, as large as fits there.
static void set_on(unsigned threads) {
    const StartKind *body, *thing; StartWork a, b; Mesh s; size_t pieces = 0, n = 0; Maker k;
    while (start_nth(n)) n++;
    do body = start_nth(die((uint32_t)n)); while (body->root);
    do thing = start_nth(die((uint32_t)n)); while (!thing->root);
    ready(&k, threads);
    const StartAsk of = ask_of(body, die((uint32_t)forms_of(body))), on = ask_of(thing, die((uint32_t)forms_of(thing)));
    if (start_lay(&k.m, &of, &a) && start_lay(&k.m, &on, &b)) {
        const StartSpot *p = &a.spots.p[die((uint32_t)a.spots.n)], *r = start_place(&b.spots, thing->root); const double by = p->r / r->r;
        told(&on); snprintf(what + strlen(what), sizeof what - strlen(what), " on %s %s at %s", body->name, body->forms[0] ? body->forms[of.form] : "", p->name);
        const RShape part_ = start_larger(&k.m, &b.shape, by); const Xf from = start_way(dmul(r->at, by), dmul(r->out, -1.), r->front, 1.), to = start_way(dsub(p->at, dmul(p->out, p->r * .35)), p->out, p->front, 1.); Xf back = xf_none();
        for (int r_ = 0; r_ < 3; r_++) { for (int c = 0; c < 3; c++) back.m[r_][c] = from.m[c][r_]; back.m[r_][3] = -(from.m[0][r_] * from.m[0][3] + from.m[1][r_] * from.m[1][3] + from.m[2][r_] * from.m[2][3]); }
        const Xf lies = xf_after(&to, &back); size_t cap = 0; RSolid *moved = mem_grow(&k.m, NULL, &cap, 1, sizeof *moved); *moved = (RSolid){.is = SOLID_MOVED, .moved = {part_, lies}};
        RClay *c = &a.shape.solid->model->clay; RClayStep o = {.is = CLAY_IS_MELD, .join = {true, p->r * .5}};
        PUSH(&k.m, o.of, ((RShape){.is = R_SHAPE_SOLID, .solid = moved})); PUSH(&k.m, c->steps, o);
        if (made(&k, &a.shape, &s, &pieces) && pieces != 1) amiss(crumb(&k, &s, pieces));
        points += s.at.n;
    }
    done(&k);
}
/// Laid larger, turned and moved: each number of its steps where it should be.
static size_t larger(void) {
    const StartKind *k; size_t n = 0;
    for (size_t i = 0; (k = start_nth(i)); i++, n++) {
        Mem m; StartWork w; const StartAsk a = ask_of(k, 0);
        mem_open(&m); told(&a);
        if (start_lay(&m, &a, &w)) {
            const double by = .3 + 4. * part(); const RShape big = start_larger(&m, &w.shape, by); const RClay *was = &w.shape.solid->model->clay, *is = &big.solid->model->clay;
            if (big.solid->is != SOLID_MODEL || is->steps.n != was->steps.n) amiss("larger it is another shape");
            else for (size_t s = 0; s < is->steps.n; s++) {
                for (size_t j = 0; j < is->steps.p[s].at.n; j++) if (dlen(dsub(is->steps.p[s].at.p[j], dmul(was->steps.p[s].at.p[j], by))) > 1e-9 * by) { amiss("a place did not grow with it"); break; }
                if (fabs(is->steps.p[s].join.v - was->steps.p[s].join.v * by) > 1e-9) amiss("a join did not grow with it");
            }
            steps_sound(is);
        }
        mem_close(&m);
    }
    return n;
}
/// Whether that was asked for of those above; `bad` says how much went wrong.
static bool test_live(int n, char **a) {
    if (n > 2 && !strcmp(a[1], "laid")) { const size_t many = laid_all(atoi(a[2])); printf("%zu starts laid, %zu places, %d wrong\n", many, places, bad); }
    else if (n > 1 && !strcmp(a[1], "larger")) { const size_t many = larger(); printf("%zu kinds larger, %d wrong\n", many, bad); }
    else if (n > 5 && !strcmp(a[1], "skin")) {
        const StartKind *k; size_t many = 0;
        for (size_t i = (size_t)atoi(a[3]); i < (size_t)atoi(a[4]) && (k = start_nth(i)); i++) for (size_t f = 0; f < forms_of(k); f++) for (int e = 0; e < 2; e++, many++) { StartAsk one = ask_of(k, f); dice = (uint32_t)(i * 97 + f * 31 + 5); if (e) anywhere(&one); skinned(&one, (unsigned)atoi(a[2]), atof(a[5])); }
        printf("%zu made, %zu points, places at most %.1f%% of a thing off its skin, %d wrong\n", many, points, (double)worst * 100., bad);
    } else if (n > 4 && !strcmp(a[1], "looked")) {
        const StartKind *k; size_t many = 0;
        for (size_t i = (size_t)atoi(a[3]); i < (size_t)atoi(a[4]) && (k = start_nth(i)); i++) for (size_t f = 0; f < forms_of(k); f++, many++) { const StartAsk one = ask_of(k, f); looked_at(&one, (unsigned)atoi(a[2])); }
        printf("%zu looked at, %zu points, %d wrong\n", many, points, bad);
    } else if (n > 3 && !strcmp(a[1], "set")) { for (int i = 0; i < atoi(a[3]); i++) set_on((unsigned)atoi(a[2])); printf("%s set, %zu points, %d wrong\n", a[3], points, bad); }
    else return false;
    return true;
}
