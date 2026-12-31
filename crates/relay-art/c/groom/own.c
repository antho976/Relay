// Reads what groom/own.h says. Files are not to be trusted: every list is held against the points it is for, and every number against what it may be.
#include "groom/own.h"
#include "model/npz.h"
#include "probe/pack.h"
#include "probe/probe.h"
#include "rig/rig.h"

static const char ASKED[] = "np.savez(path, v=points (n, 3) metres, Z up, f=triangles (m, 3), length=(n,) metres), and if wanted by point: density, clump, curl, stiff, under (0 to 1), lie (n, 3), root and tip (n, 3) colours, wide, lock and wave metres, fly 0 to 1, other (n, 3) a colour that `often` (0 to 1) of the hairs have; or lines=(k, p, 3), wide=(k,), root, tip; or locks=(k, p, 3), the middle of each lock, and any of these by lock";
/// What there may be, how many numbers each has at a point, and between which they lie.
typedef enum { OWN_LENGTH, OWN_DENSITY, OWN_CLUMP, OWN_CURL, OWN_STIFF, OWN_UNDER, OWN_WIDE, OWN_LOCK, OWN_WAVE, OWN_FLY, OWN_OFTEN, OWN_LIE, OWN_ROOT, OWN_TIP, OWN_OTHER, OWNS } Which;
static const struct { const char *name, *mark; size_t each; double lo, hi; const char *is; } OF[OWNS] = {
    {"length", "_LENGTH", 1, 0., 3., "metres, 0 where it is bare: 2 cm are 0.02"}, {"density", "_DENSITY", 1, 0., 100., "0 for none and 1 for the usual"},
    {"clump", "_CLUMP", 1, 0., 1., "0 to 1"}, {"curl", "_CURL", 1, 0., 1., "0 to 1"}, {"stiff", "_STIFF", 1, 0., 1., "0 to 1"}, {"under", "_UNDER", 1, 0., 1., "the share that is short wool, 0 to 1"},
    {"wide", "_WIDE", 1, 1e-6, 0.02, "metres across: a hair of 0.08 mm is 0.00008"}, {"lock", "_LOCK", 1, 0., 0.5, "metres across: long hair falls into locks so wide, 0.012 for 12 mm, and 0 into none"},
    {"wave", "_WAVE", 1, 0.0005, 3., "metres of hair in one wave of it: 0.03 for 3 cm; how far it waves is `curl`"}, {"fly", "_FLY", 1, 0., 1., "the share that goes its own way, out of its lock, 0 to 1"}, {"often", "_OFTEN", 1, 0., 1., "the share of the hairs that are of the colour `other`, 0 to 1"},
    {"lie", "_LIE", 3, -1e9, 1e9, "a way, (x, y, z)"},
    {"root", "_ROOT", 3, 0., 255., "a colour as on a screen, 0..1 or uint8"}, {"tip", "_TIP", 3, 0., 255., "a colour as on a screen, 0..1 or uint8"}, {"other", "_OTHER", 3, 0., 255., "a colour as on a screen, 0..1 or uint8"}};

static const ImportArray *named(const ImportArrays *l, const char *name) { for (size_t i = 0; i < l->n; i++) if (!strcmp(l->p[i].name, name)) return &l->p[i]; return NULL; }
bool groom_own_is(const void *file, size_t n) {
    if (!import_is_npz(file, n)) return false;
    Mem own;
    mem_open(&own);
    ImportArrays all = {0};
    const bool is = !import_arrays(&own, file, n, NULL, 0, &all) && (named(&all, "length") || named(&all, "lines") || named(&all, "locks"));
    mem_close(&own);
    return is;
}
static float light_of(double x) { return (float)(x <= 0.04045 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4)); }
/// One list put where it belongs. `all`: its numbers; `off`: of a point that is not looked at, there is none.
static const char *put(Mem *m, Which k, const char *what, Reals all, bool whole_, GroomOwn *o) {
    const size_t each = SPOT(OF, k).each, n = all.n / each;
    size_t wrong = 0, first = 0;
    double at = 0., most_ = 0.;
    for (size_t i = 0; i < all.n; i++) {
        const double x = AT(all, i);
        if (isfinite(x) && x >= SPOT(OF, k).lo && x <= SPOT(OF, k).hi) { most_ = most(most_, x); continue; }
        if (!wrong || i / each != first) wrong++;
        if (wrong == 1) { first = i / each; at = x; }
    }
    if (wrong) return rig_words(m, "`%s` is %g at %s %zu%s: it is %s", SPOT(OF, k).name, at, what, first, wrong > 1 ? rig_words(m, " and wrong at %zu more", wrong - 1) : "", SPOT(OF, k).is);
    if (each == 1) {
        Floats *const TO[] = {&o->length, &o->density, &o->clump, &o->curl, &o->stiff, &o->under, &o->wide, &o->lock, &o->wave, &o->fly, &o->often};
        Floats *to = SPOT(TO, k);
        SIZED(m, *to, n);
        for (size_t i = 0; i < n; i++) AT(*to, i) = (float)AT(all, i);
        return NULL;
    }
    V3s *to = k == OWN_LIE ? &o->lie : k == OWN_ROOT ? &o->root : k == OWN_TIP ? &o->tip : &o->other;
    // Whole numbers go to 255; others to 1, or to 255 where any is over 1.
    const double by = whole_ || most_ > 1.5 ? 1. / 255. : 1.;
    SIZED(m, *to, n);
    for (size_t i = 0; i < n; i++) {
        V3 x;
        for (size_t c = 0; c < 3; c++) x.c[c] = k == OWN_LIE ? (float)AT(all, i * 3 + c) : light_of(AT(all, i * 3 + c) * by);
        AT(*to, i) = k == OWN_LIE ? unit(x) : x;
    }
    return NULL;
}
static const char *of_npz(Mem *m, Mem *own, const void *file, size_t n, GroomOwn *o) {
    static const char *const BESIDE[] = {"v", "f", "lines", "locks", "n", "uv", "c", "tri", "hue"};
    const char *need[OWNS + 4] = {"v", "f", "lines", "locks"};
    ImportArrays all = {0};
    for (size_t k = 0; k < OWNS; k++) SPOT(need, k + 4) = OF[k].name;
    const char *why = import_arrays(own, file, n, need, OWNS + 4, &all);
    if (why) return rig_words(m, "it %s", why);
    for (size_t i = 0; i < all.n; i++) {
        bool known = false;
        for (size_t k = 0; k < OWNS; k++) known |= !strcmp(AT(all, i).name, OF[k].name);
        for (size_t k = 0; k < sizeof BESIDE / sizeof *BESIDE; k++) known |= !strcmp(AT(all, i).name, BESIDE[k]);
        if (!known) return rig_words(m, "it has `%s`, which is nothing of hair: %s", AT(all, i).name, ASKED);
    }
    const ImportArray *v = named(&all, "v"), *f = named(&all, "f"), *k_ = named(&all, "locks"), *l = k_ ? k_ : named(&all, "lines");
    const char *is = k_ ? "locks" : "lines";
    if (k_ && named(&all, "lines")) return "it has `lines`, which are hairs, and `locks`, which are filled with them: each in a call of its own";
    if (l && (v || named(&all, "length"))) return rig_words(m, "it has `%s` and a skin (`v`, `length`): each in a file and a groom() of its own", is);
    size_t points = 0;
    if (l) {
        // Two or more points a line; of up to 16 lines a point is a row.
        if (l->each != 3 || l->deep < 2 || !l->rows) return rig_words(m, "its `%s` are (%zu, %zu, %zu): (lines, points of each from the root on, 3)", is, l->rows, l->deep, l->each);
        if (l->deep > 120) return rig_words(m, "its `%s` have %zu points each: 120 at most, and a hair needs some 8", is, l->deep);
        if (l->rows > (k_ ? 60000 : GROOM_OWN_LINES)) return rig_words(m, "it has %zu `%s`: %d at most in a call", l->rows, is, k_ ? 60000 : GROOM_OWN_LINES);
        points = l->rows;
        o->points = l->deep;
        o->locks = k_;
        SIZED(m, o->lines, l->rows * l->deep);
        for (size_t i = 0; i < l->rows; i++) for (size_t j = 0; j < l->deep; j++) {
            V3 *p = &AT(o->lines, i * l->deep + j);
            for (size_t c = 0; c < 3; c++) p->c[c] = (float)import_at(l, i, j, c);
            for (size_t c = 0; c < 3; c++) if (!(fabsf(p->c[c]) < 1e4f)) return rig_words(m, "point %zu of line %zu is no number, or nowhere near", j, i);
        }
    } else {
        if (!v || !f) return rig_words(m, "it has no `%s`: %s", v ? "f" : "v", ASKED);
        if (v->each != 3 || v->deep != 1 || !v->rows) return rig_words(m, "its `v` is (%zu, %zu): (points, 3)", v->rows, v->each);
        if (f->each != 3 || f->deep != 1 || !f->rows || f->kind == 'f') return rig_words(m, "its `f` is (%zu, %zu)%s: (triangles, 3), whole numbers from 0", f->rows, f->each, f->kind == 'f' ? " and no whole numbers" : "");
        if (v->rows > 4000000 || f->rows > 4000000) return "its skin is too large: hair needs a point every some millimetres, 4 million at most";
        points = v->rows;
        SIZED(m, o->at, points);
        SIZED(m, o->tris, f->rows);
        for (size_t i = 0; i < points; i++) for (size_t c = 0; c < 3; c++) {
            AT(o->at, i).c[c] = (float)import_at(v, i, 0, c);
            if (!(fabsf(AT(o->at, i).c[c]) < 1e4f)) return rig_words(m, "point %zu is no number, or nowhere near", i);
        }
        for (size_t t = 0; t < f->rows; t++) for (size_t c = 0; c < 3; c++) {
            const double x = import_at(f, t, 0, c);
            if (!(x >= 0. && x < (double)points)) return rig_words(m, "triangle %zu has the point %.0f, and there are %zu", t, x, points);
            AT(o->tris, t).v[c] = (uint32_t)x;
        }
    }
    for (Which k = 0; k < OWNS; k++) {
        const ImportArray *a = named(&all, SPOT(OF, k).name);
        if (!a) continue;
        if (k_ && (k == OWN_LENGTH || k == OWN_LIE)) return rig_words(m, "it has `locks` and `%s`: the lines themselves say how long hair is and which way it goes", SPOT(OF, k).name);
        if (l && !k_ && k != OWN_WIDE && k != OWN_ROOT && k != OWN_TIP) return rig_words(m, "it has `lines`, which are the hairs themselves, and `%s`: beside them go wide, root and tip alone", SPOT(OF, k).name);
        if (a->rows != points || a->each != SPOT(OF, k).each || a->deep != 1) return rig_words(m, "its `%s` is (%zu, %zu) for %zu %s: (%zu, %zu) is wanted, %s", SPOT(OF, k).name, a->rows, a->deep > 1 ? a->deep : a->each, points, l ? "lines" : "points", points, SPOT(OF, k).each, SPOT(OF, k).is);
        Reals x = {0};
        SIZED(own, x, points * a->each);
        for (size_t i = 0; i < points; i++) for (size_t c = 0; c < a->each; c++) AT(x, i * a->each + c) = import_at(a, i, 0, c);
        if ((why = put(m, k, l ? "line" : "point", x, a->kind != 'f', o))) return why;
    }
    return NULL;
}
static bool has(const ProbeMark *a, uint32_t v) { return v < a->has.n && AT(a->has, v); }
static const char *of_glb(Mem *m, Mem *own, const void *file, size_t n, GroomOwn *o) {
    Bytes b = {(uint8_t *)(uintptr_t)file, n, n};
    ProbeFile f;
    const char *why = probe_plain(own, &b, true);
    if (!why) why = probe_read(own, b.p, b.n, &f);
    if (why) return rig_words(m, "%s", why);
    // Its other surfaces, eyes or claws, have no length and are left out.
    const ProbeMark *length = NULL;
    for (size_t i = 0; i < f.marks.n; i++) if (!strcmp(AT(f.marks, i).name, OF[OWN_LENGTH].mark)) length = &AT(f.marks, i);
    if (!length) return "none of its points has `_LENGTH`: a .glb says how long hair is at each point by an attribute of that name (a float, metres), and by _LIE, _DENSITY, _CLUMP, _CURL, _STIFF, _UNDER, _ROOT, _TIP the rest";
    Ids to = {0}, from = {0};
    SIZED(own, to, f.at.n);
    FILL(to, UINT32_MAX);
    for (size_t t = 0; t < f.tris.n; t++) {
        Tri x = AT(f.tris, t);
        if (!has(length, x.v[0]) || !has(length, x.v[1]) || !has(length, x.v[2])) continue;
        for (int k = 0; k < 3; k++) {
            uint32_t *is = &AT(to, x.v[k]);
            if (*is == UINT32_MAX) { *is = (uint32_t)from.n; PUSH(own, from, x.v[k]); PUSH(m, o->at, AT(f.at, x.v[k])); }
            x.v[k] = *is;
        }
        PUSH(m, o->tris, x);
    }
    for (Which k = 0; k < OWNS; k++) for (size_t i = 0; i < f.marks.n; i++) {
        const ProbeMark *a = &AT(f.marks, i);
        if (strcmp(a->name, SPOT(OF, k).mark)) continue;
        const size_t each = SPOT(OF, k).each;
        if (a->each < each) return rig_words(m, "its `%s` has %zu numbers a point, and %zu are wanted: %s", a->name, a->each, each, SPOT(OF, k).is);
        Reals x = {0};
        SIZED(own, x, from.n * each);
        for (size_t p = 0; p < from.n; p++) {
            if (!has(a, AT(from, p))) return rig_words(m, "its `%s` is not on every surface that has `_LENGTH`", a->name);
            for (size_t c = 0; c < each; c++) AT(x, p * each + c) = (double)AT(a->of, AT(from, p) * a->each + c);
        }
        if ((why = put(m, k, "point", x, false, o))) return why;
    }
    return NULL;
}
bool groom_own_read(Mem *m, const void *file, size_t n, const char *name, GroomOwn *out, const char **why) {
    Mem own;
    mem_open(&own);
    *out = (GroomOwn){0};
    const char *bad = import_is_npz(file, n) ? of_npz(m, &own, file, n, out) : of_glb(m, &own, file, n, out);
    if (!bad && !out->points) {
        float long_ = 0.f;
        for (size_t i = 0; i < out->length.n; i++) long_ = mostf(long_, AT(out->length, i));
        if (!out->length.n) bad = rig_words(m, "it has no `length`: %s", ASKED);
        else if (!(long_ > 0.f)) bad = "its `length` is 0 everywhere: metres at each point";
    }
    mem_close(&own);
    if (bad) *why = rig_words(m, "%s: %s", name, bad);
    return !bad;
}
