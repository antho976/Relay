// The mesh that is modelled on: faces of any number of sides, how they hang together, what was named, and the way in and out of it.
#include "edit/in.h"
#include "base/sort.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

Why edit_why(Mem *mem, const char *how, ...) {
    va_list a, b;
    va_start(a, how);
    va_copy(b, a);
    const int n = vsnprintf(NULL, 0, how, a);
    va_end(a);
    size_t cap = 0;
    char *p = mem_grow(mem, NULL, &cap, (size_t)(n < 0 ? 0 : n) + 1, 1);
    if (n > 0) vsnprintf(p, (size_t)n + 1, how, b);
    va_end(b);
    return p;
}
const char *edit_spot(Mem *mem, D3 p) {
    for (int k = 0; k < 3; k++) if (fabs(p.c[k]) < 5e-7) p.c[k] = 0.;
    return edit_why(mem, "(%.4g, %.4g, %.4g)", p.c[0], p.c[1], p.c[2]);
}

// ---- how faces hang together
EditNet edit_net(Mem *own, const EditMesh *e) {
    EditNet n = {0};
    Keyeds by = {0}, spare = {0};
    SIZED(own, n.edge, e->c.n); SIZED(own, n.face, e->c.n);
    FILL(n.edge, NONE); FILL(n.face, NONE);
    for (size_t f = 0; f < e->f.n; f++) {
        const EditFace *x = &e->f.p[f];
        for (uint32_t k = 0; k < x->n; k++) {
            const uint32_t a = AT(e->c, x->from + k), b = AT(e->c, x->from + (k + 1 == x->n ? 0 : k + 1));
            AT(n.face, x->from + k) = (uint32_t)f;
            PUSH(own, by, (Keyed){(uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a), x->from + k});
        }
    }
    sort_keyed(own, &by, &spare, 1);
    size_t mark = 0;
    for (size_t i = 0; i < by.n; ) {
        EditEdge x = {.a = (uint32_t)(by.p[i].key >> 32), .b = (uint32_t)by.p[i].key, .c = {NONE, NONE}, .mark = NONE};
        size_t k = i;
        for (; k < by.n && by.p[k].key == by.p[i].key; k++) {
            const uint32_t c = by.p[k].v;
            const int side = AT(e->c, c) == x.a ? 0 : 1;
            if (x.c[side] == NONE) x.c[side] = c;
            AT(n.edge, c) = (uint32_t)n.e.n;
            x.many++;
        }
        for (; mark < e->e.n && ((uint64_t)e->e.p[mark].a << 32 | e->e.p[mark].b) < by.p[i].key; mark++) { }
        if (mark < e->e.n && ((uint64_t)e->e.p[mark].a << 32 | e->e.p[mark].b) == by.p[i].key) x.mark = (uint32_t)mark;
        PUSH(own, n.e, x);
        i = k;
    }
    return n;
}
uint32_t edit_edge(const EditNet *n, uint32_t a, uint32_t b) {
    const uint64_t key = (uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a);
    size_t lo = 0, hi = n->e.n;
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2;
        if (((uint64_t)n->e.p[mid].a << 32 | n->e.p[mid].b) < key) lo = mid + 1; else hi = mid;
    }
    return lo < n->e.n && ((uint64_t)n->e.p[lo].a << 32 | n->e.p[lo].b) == key ? (uint32_t)lo : NONE;
}
D3 edit_area(const EditMesh *e, uint32_t f) {
    const EditFace *x = &AT(e->f, f);
    D3 sum = {{0., 0., 0.}};
    if (x->n < 3) return sum;
    const D3 o = AT(e->at, AT(e->c, x->from));
    D3 was = dsub(AT(e->at, AT(e->c, x->from + 1)), o);
    for (uint32_t k = 2; k < x->n; k++) {
        const D3 is = dsub(AT(e->at, AT(e->c, x->from + k)), o);
        sum = dadd(sum, dcross(was, is));
        was = is;
    }
    return dmul(sum, .5);
}
D3 edit_middle(const EditMesh *e, uint32_t f) {
    const EditFace *x = &AT(e->f, f);
    D3 sum = {{0., 0., 0.}};
    for (uint32_t k = 0; k < x->n; k++) sum = dadd(sum, AT(e->at, AT(e->c, x->from + k)));
    return dmul(sum, 1. / (double)(x->n ? x->n : 1));
}
D3s edit_normals(Mem *own, const EditMesh *e) {
    D3s out = {0};
    SIZED(own, out, e->at.n);
    FILL(out, ((D3){{0., 0., 0.}}));
    for (uint32_t f = 0; f < e->f.n; f++) {
        const EditFace *x = &AT(e->f, f);
        const D3 n = edit_normal(e, f);
        // By the angle at the point, so that it does not hang on how a flat side is cut into faces.
        for (uint32_t k = 0; k < x->n; k++) {
            const uint32_t v = AT(e->c, x->from + k);
            const D3 p = AT(e->at, v), a = dway(dsub(AT(e->at, AT(e->c, x->from + (k + 1) % x->n)), p)), b = dway(dsub(AT(e->at, AT(e->c, x->from + (k + x->n - 1) % x->n)), p));
            AT(out, v) = dadd(AT(out, v), dmul(n, acos(within(ddot(a, b), -1., 1.))));
        }
    }
    for (size_t i = 0; i < out.n; i++) out.p[i] = dway(out.p[i]);
    return out;
}
double edit_span(const EditMesh *e) {
    if (!e->at.n) return 0.;
    D3 lo = e->at.p[0], hi = lo;
    for (size_t i = 0; i < e->at.n; i++) for (int k = 0; k < 3; k++) { lo.c[k] = least(lo.c[k], e->at.p[i].c[k]); hi.c[k] = most(hi.c[k], e->at.p[i].c[k]); }
    return dlen(dsub(hi, lo));
}

// ---- what a step makes
uint32_t edit_point(Edit *w, D3 at, uint32_t like) {
    EditMesh *e = w->e;
    if (e->at.n >= NONE - 1) give_up("a mesh of more points than there are numbers for");
    const uint32_t label = like == NONE ? 0 : AT(e->label, like);
    for (size_t l = 0; l < e->layers.n; l++) { const float v = like == NONE ? 0.f : AT(e->layers.p[l].v, like); PUSH(w->m, e->layers.p[l].v, v); }
    PUSH(w->m, e->at, at);
    PUSH(w->m, e->label, label);
    return (uint32_t)e->at.n - 1;
}
uint32_t edit_between(Edit *w, uint32_t a, uint32_t b, double t) {
    EditMesh *e = w->e;
    const uint32_t p = edit_point(w, dbetween(AT(e->at, a), AT(e->at, b), t), NONE);
    for (size_t l = 0; l < e->layers.n; l++) { Floats *v = &e->layers.p[l].v; AT(*v, p) = AT(*v, a) + (AT(*v, b) - AT(*v, a)) * (float)t; }
    return p;
}
static uint32_t corners(Edit *w, const uint32_t *c, size_t n) {
    EditMesh *e = w->e;
    const size_t from = e->c.n;
    if (from + n >= NONE) give_up("a mesh of more corners than there are numbers for");
    for (size_t k = 0; k < n; k++) { const uint32_t v = c[k]; PUSH(w->m, e->c, v); }
    return (uint32_t)from;
}
uint32_t edit_face(Edit *w, const uint32_t *c, size_t n, uint32_t like) {
    EditMesh *e = w->e;
    EditFace f = like == NONE ? (EditFace){0} : AT(e->f, like);
    f.from = corners(w, c, n);
    f.n = (uint32_t)n;
    PUSH(w->m, e->f, f);
    return (uint32_t)e->f.n - 1;
}
void edit_reface(Edit *w, uint32_t f, const uint32_t *c, size_t n) {
    const uint32_t from = n ? corners(w, c, n) : 0;
    AT(w->e->f, f).from = from;
    AT(w->e->f, f).n = (uint32_t)n;
}
void edit_mark(Edit *w, uint32_t a, uint32_t b, uint32_t label, float crease) {
    if (a == b || (!label && crease == 0.f)) return;
    PUSH(w->m, w->e->e, (EditMark){a < b ? a : b, a < b ? b : a, label, crease});
}
static uint32_t both_labels(Mem *m, EditMesh *e, uint32_t a, uint32_t b) {
    if (a == b || !b) return a;
    for (size_t i = 0; i < AT(e->sets, b).n; i++) a = edit_label(m, e, a, AT(AT(e->sets, b), i));
    return a;
}
void edit_settle(Edit *w) {
    EditMesh *e = w->e;
    Ids c = {0}, to = {0};
    size_t faces = 0;
    for (size_t f = 0; f < e->f.n; f++) {
        EditFace x = e->f.p[f];
        const size_t from = c.n;
        // One point twice in a row is one corner.
        for (uint32_t k = 0; k < x.n; k++) { const uint32_t v = AT(e->c, x.from + k); if (c.n == from || AT(c, c.n - 1) != v) PUSH(w->own, c, v); }
        while (c.n > from + 1 && AT(c, c.n - 1) == AT(c, from)) c.n--;
        // Nor is there anything of a face that goes out along an edge and back.
        for (bool again = true; again && c.n > from + 2; ) {
            again = false;
            const size_t n = c.n - from;
            for (size_t k = 0; k < n && !again; k++) if (AT(c, from + (k + n - 1) % n) == AT(c, from + (k + 1) % n)) {
                const size_t one = from + k, two = from + (k + 1) % n, first = one < two ? one : two, last = one < two ? two : one;
                for (size_t i = last; i + 1 < c.n; i++) c.p[i] = c.p[i + 1];
                c.n--;
                for (size_t i = first; i + 1 < c.n; i++) c.p[i] = c.p[i + 1];
                c.n--;
                again = true;
            }
        }
        if (c.n < from + 3) { c.n = from; continue; }
        x.from = (uint32_t)from;
        x.n = (uint32_t)(c.n - from);
        e->f.p[faces++] = x;
    }
    e->f.n = faces;
    SIZED(w->own, to, e->at.n);
    FILL(to, NONE);
    for (size_t i = 0; i < c.n; i++) AT(to, c.p[i]) = 0;
    uint32_t points = 0;
    for (size_t i = 0; i < to.n; i++) {
        if (to.p[i] == NONE) continue;
        e->at.p[points] = AT(e->at, i);
        e->label.p[points] = AT(e->label, i);
        for (size_t l = 0; l < e->layers.n; l++) e->layers.p[l].v.p[points] = AT(e->layers.p[l].v, i);
        to.p[i] = points++;
    }
    e->at.n = e->label.n = points;
    for (size_t l = 0; l < e->layers.n; l++) e->layers.p[l].v.n = points;
    SIZED(w->m, e->c, c.n);
    for (size_t i = 0; i < c.n; i++) e->c.p[i] = AT(to, c.p[i]);
    // Marks in the order of their edges, one for each, and none of an edge that is no more.
    Keyeds by = {0}, spare = {0};
    for (size_t i = 0; i < e->e.n; i++) {
        const uint32_t a = AT(to, e->e.p[i].a), b = AT(to, e->e.p[i].b);
        if (a == NONE || b == NONE) continue;
        PUSH(w->own, by, (Keyed){(uint64_t)(a < b ? a : b) << 32 | (a < b ? b : a), (uint32_t)i});
    }
    sort_keyed(w->own, &by, &spare, 1);
    const EditMarks was = e->e;
    e->e = (EditMarks){0};
    if (by.n) {
        const EditNet n = edit_net(w->own, e);
        for (size_t i = 0; i < by.n; ) {
            EditMark x = {.a = (uint32_t)(by.p[i].key >> 32), .b = (uint32_t)by.p[i].key};
            const uint64_t key = by.p[i].key;
            for (; i < by.n && by.p[i].key == key; i++) {
                const EditMark *o = &AT(was, by.p[i].v);
                x.label = both_labels(w->m, e, x.label, o->label);
                x.crease = mostf(x.crease, o->crease);
            }
            if ((x.label || x.crease != 0.f) && edit_edge(&n, x.a, x.b) != NONE) PUSH(w->m, e->e, x);
        }
    }
}

// ---- names
uint32_t edit_named(Mem *m, EditMesh *e, const char *name) {
    for (size_t i = 0; i < e->names.n; i++) if (!strcmp(e->names.p[i], name)) return (uint32_t)i;
    const char *own = edit_why(m, "%s", name);
    PUSH(m, e->names, own);
    return (uint32_t)e->names.n - 1;
}
bool edit_has(const EditMesh *e, uint32_t label, uint32_t name) {
    const Ids *l = &AT(e->sets, label);
    for (size_t i = 0; i < l->n; i++) if (l->p[i] == name) return true;
    return false;
}
static uint32_t set_of(Mem *m, EditMesh *e, const uint32_t *p, size_t n) {
    for (size_t i = 0; i < e->sets.n; i++) if (e->sets.p[i].n == n && (!n || !memcmp(e->sets.p[i].p, p, n * sizeof *p))) return (uint32_t)i;
    Ids l = {0};
    for (size_t i = 0; i < n; i++) { const uint32_t x = p[i]; PUSH(m, l, x); }
    PUSH(m, e->sets, l);
    return (uint32_t)e->sets.n - 1;
}
uint32_t edit_label(Mem *m, EditMesh *e, uint32_t label, uint32_t name) {
    if (edit_has(e, label, name)) return label;
    Mem own;
    mem_open(&own);
    Ids l = {0};
    const Ids *was = &AT(e->sets, label);
    size_t i = 0;
    for (; i < was->n && was->p[i] < name; i++) PUSH(&own, l, was->p[i]);
    PUSH(&own, l, name);
    for (; i < was->n; i++) PUSH(&own, l, was->p[i]);
    const uint32_t out = set_of(m, e, l.p, l.n);
    mem_close(&own);
    return out;
}
static bool hangs_on(const char *name, const char *title) { const size_t n = strlen(title); return !strncmp(name, title, n) && (!name[n] || name[n] == '.'); }
void edit_forget(Edit *w) {
    EditMesh *e = w->e;
    Flags gone = {0};
    bool any = false;
    for (size_t i = 0; i < e->names.n; i++) { const bool g = hangs_on(e->names.p[i], "last") || (w->s->name && hangs_on(e->names.p[i], w->s->name)); any |= g; PUSH(w->own, gone, g); }
    if (!any) return;
    // What each label is without them. The list grows while it is gone through; what is new has none of them.
    Ids to = {0};
    const size_t sets = e->sets.n;
    for (size_t i = 0; i < sets; i++) {
        Ids l = {0};
        for (size_t k = 0; k < AT(e->sets, i).n; k++) { const uint32_t x = AT(AT(e->sets, i), k); if (!AT(gone, x)) PUSH(w->own, l, x); }
        const uint32_t one = set_of(w->m, e, l.p, l.n);
        PUSH(w->own, to, one);
    }
    for (size_t i = 0; i < e->f.n; i++) e->f.p[i].label = AT(to, e->f.p[i].label);
    for (size_t i = 0; i < e->label.n; i++) e->label.p[i] = AT(to, e->label.p[i]);
    for (size_t i = 0; i < e->e.n; i++) e->e.p[i].label = AT(to, e->e.p[i].label);
}
EditTitle edit_title(Edit *w, const char *more) {
    EditTitle t = {.own = NONE};
    t.last = edit_named(w->m, w->e, edit_why(w->own, "last%s", more));
    if (w->s->name) t.own = edit_named(w->m, w->e, edit_why(w->own, "%s%s", w->s->name, more));
    return t;
}

// ---- a face as triangles
static double turn2(D2 a, D2 b, D2 c) { return (b.c[0] - a.c[0]) * (c.c[1] - a.c[1]) - (b.c[1] - a.c[1]) * (c.c[0] - a.c[0]); }
static double apart2(D2 a, D2 b) { return (a.c[0] - b.c[0]) * (a.c[0] - b.c[0]) + (a.c[1] - b.c[1]) * (a.c[1] - b.c[1]); }
/// How good a triangle point `i` and its neighbours make: its area by its sides' squares; below 0 where it cannot be taken off.
static double ear(const D2s *p, const Ids *prev, const Ids *next, uint32_t i, uint32_t start, double tiny) {
    const uint32_t a = AT(*prev, i), b = AT(*next, i);
    const D2 A = AT(*p, a), I = AT(*p, i), B = AT(*p, b);
    const double area = turn2(A, I, B);
    if (!(area > tiny)) return -1.;
    uint32_t k = start;
    do {
        const D2 q = AT(*p, k);
        if (k != a && k != i && k != b && turn2(A, I, q) >= -tiny && turn2(I, B, q) >= -tiny && turn2(B, A, q) >= -tiny && apart2(q, A) > tiny && apart2(q, B) > tiny) return -1.;
        k = AT(*next, k);
    } while (k != start);
    return area / (apart2(A, I) + apart2(I, B) + apart2(B, A));
}
void edit_ears(Mem *own, const D3s *at, const uint32_t *c, size_t n, Ids *out) {
    if (n < 3) return;
    D3 sum = {{0., 0., 0.}};
    const D3 o = AT(*at, c[0]);
    for (size_t k = 1; k + 1 < n; k++) sum = dadd(sum, dcross(dsub(AT(*at, c[k]), o), dsub(AT(*at, c[k + 1]), o)));
    const D3 z = dlen(sum) > 1e-300 ? dway(sum) : d3(0., 0., 1.), x = frame_upright(z), y = dcross(z, x);
    D2s p = {0};
    Ids prev = {0}, next = {0};
    Reals good = {0};
    double wide_ = 0.;
    for (size_t k = 0; k < n; k++) {
        const D3 q = dsub(AT(*at, c[k]), o);
        PUSH(own, p, d2(ddot(q, x), ddot(q, y)));
        PUSH(own, prev, (uint32_t)((k + n - 1) % n));
        PUSH(own, next, (uint32_t)((k + 1) % n));
        wide_ = most(wide_, ddot(q, q));
    }
    const double tiny = wide_ * 1e-12;
    for (uint32_t k = 0; k < n; k++) PUSH(own, good, ear(&p, &prev, &next, k, 0, tiny));
    uint32_t start = 0;
    for (size_t left = n; left > 3; left--) {
        uint32_t best = NONE;
        for (int again = 0; again < 2 && best == NONE; again++) {
            uint32_t k = start;
            do {
                if (again) AT(good, k) = ear(&p, &prev, &next, k, start, tiny);
                if (AT(good, k) > 0. && (best == NONE || AT(good, k) > AT(good, best))) best = k;
                k = AT(next, k);
            } while (k != start);
        }
        // It crosses itself, or has no width: the point that turns most, whatever lies in its way.
        if (best == NONE) {
            uint32_t k = start;
            double least_ = -INFINITY;
            do {
                const double t = turn2(AT(p, AT(prev, k)), AT(p, k), AT(p, AT(next, k)));
                if (t > least_) { least_ = t; best = k; }
                k = AT(next, k);
            } while (k != start);
            if (best == NONE) best = start;
        }
        const uint32_t a = AT(prev, best), b = AT(next, best);
        PUSH(own, *out, c[a]); PUSH(own, *out, c[best]); PUSH(own, *out, c[b]);
        AT(next, a) = b;
        AT(prev, b) = a;
        start = a;
        AT(good, a) = ear(&p, &prev, &next, a, start, tiny);
        AT(good, b) = ear(&p, &prev, &next, b, start, tiny);
    }
    const uint32_t a = start, b = AT(next, a), d = AT(next, b);
    PUSH(own, *out, c[a]); PUSH(own, *out, c[b]); PUSH(own, *out, c[d]);
}

// ---- the way in
/// Triangles that lie flat, as faces with as many sides as they have together: the one loop round them, or, where there is a hole in them, as few as go round it.
typedef struct { Mem *own; const EditMesh *e; const EditNet *n; Ids group; } Flat;
static bool level(const Flat *w, uint32_t f, D3 at, D3 way, double off) {
    const EditFace *x = &AT(w->e->f, f);
    for (uint32_t k = 0; k < x->n; k++) if (fabs(ddot(dsub(AT(w->e->at, AT(w->e->c, x->from + k)), at), way)) > off) return false;
    return ddot(edit_normal(w->e, f), way) > .99996;
}
/// `a` and `b` as one, over the edge they share from `u` to `v` (as `a` runs it) and those next to it; false where that is no simple loop.
static bool merged(Mem *own, const Ids *a, const Ids *b, uint32_t u, uint32_t v, Ids *out) {
    const size_t n = a->n, m = b->n;
    size_t i = 0, j = 0;
    while (i < n && !(AT(*a, i) == u && AT(*a, (i + 1) % n) == v)) i++;
    while (j < m && !(AT(*b, j) == v && AT(*b, (j + 1) % m) == u)) j++;
    if (i == n || j == m) return false;
    // `more` edges along `a` after this one, `back` before it.
    size_t more = 0, back = 0;
    while (more + 2 < n && more + 2 < m && AT(*a, (i + 2 + more) % n) == AT(*b, (j + m - 1 - more) % m)) more++;
    while (back + more + 2 < n && back + more + 2 < m && AT(*a, (i + n - 1 - back) % n) == AT(*b, (j + 2 + back) % m)) back++;
    const size_t shared = 1 + more + back;
    if (shared + 1 >= n + m - shared) return false;
    out->n = 0;
    for (size_t k = 0; k <= n - shared; k++) PUSH(own, *out, AT(*a, (i + 1 + more + k) % n));
    for (size_t k = 1; k < m - shared; k++) PUSH(own, *out, AT(*b, (j + 1 + back + k) % m));
    for (size_t x = n - shared + 1; x < out->n; x++) for (size_t y = 0; y <= n - shared; y++) if (out->p[x] == out->p[y]) return false;
    return out->n >= 3;
}
typedef struct { double key; uint32_t edge; } Longest;
LIST(Longest, Longests);
static int longer(const void *a, const void *b) {
    const Longest *x = a, *y = b;
    return x->key > y->key ? -1 : x->key < y->key ? 1 : x->edge < y->edge ? -1 : x->edge > y->edge;
}
static uint32_t top_of(Ids *up, uint32_t x) { while (AT(*up, x) != x) { const uint32_t o = AT(*up, AT(*up, x)); AT(*up, x) = o; x = o; } return x; }
/// How much a pair of triangles looks like four sides that belong together, 0 for not at all: nearly flat, no corner too sharp or too blunt.
static double paired(const EditMesh *e, const uint32_t q[4], D3 n, D3 m) {
    if (ddot(n, m) < .8) return 0.;
    double worst = 0.;
    for (int k = 0; k < 4; k++) {
        const D3 p = AT(e->at, q[k]), a = dway(dsub(AT(e->at, q[(k + 1) % 4]), p)), b = dway(dsub(AT(e->at, q[(k + 3) % 4]), p));
        if (ddot(dcross(a, b), dadd(n, m)) <= 0.) return 0.;
        worst = most(worst, fabs(ddot(a, b)));
    }
    return worst < .75 ? 1. - worst : 0.;
}
Why edit_open(Mem *mem, const Mesh *was, EditMesh *out) {
    *out = (EditMesh){0};
    if (!faces_of(was)) return "there is nothing of it";
    if (was->corners.n > 40000000) return "it has more faces than edit() goes through: .fewer(tris=200000) first";
    Mem own;
    mem_open(&own);
    const Mesh m = mesh_weld(&own, was, 1e-6f, 1);
    EditMesh e = {0};
    Ids none = {0};
    PUSH(mem, e.sets, none);
    for (size_t i = 0; i < m.at.n; i++) { PUSH(mem, e.at, wide(m.at.p[i])); PUSH(mem, e.label, 0); }
    const Layer *wear = mesh_layer(&m, "wear"), *inner = mesh_layer(&m, "inner");
    if (wear && (wear->by != BY_FACE || wear->data.kind != OF_F32)) wear = NULL;
    if (inner && (inner->by != BY_FACE || inner->data.kind != OF_F32)) inner = NULL;
    for (size_t l = 0; l < m.layers.n; l++) {
        const Layer *x = &m.layers.p[l];
        if (x->by != BY_POINT || x->data.kind != OF_F32 || strncmp(x->name, "mark:", 5)) continue;
        EditLayer o = {.name = edit_why(mem, "%s", x->name)};
        for (size_t i = 0; i < x->data.f32.n; i++) PUSH(mem, o.v, x->data.f32.p[i]);
        PUSH(mem, e.layers, o);
    }
    Edit w = {.m = mem, .own = &own, .e = &e};
    for (size_t f = 0; f < faces_of(&m); f++) {
        const uint32_t at = edit_face(&w, &AT(m.corners, AT(m.from, f)), AT(m.from, f + 1) - AT(m.from, f), NONE);
        e.f.p[at].wear = wear ? AT(wear->data.f32, f) : 0.f;
        e.f.p[at].inner = inner ? AT(inner->data.f32, f) : 0.f;
    }
    edit_settle(&w);
    if (!e.f.n) { mem_close(&own); return "every face of it is without width"; }
    const EditNet n = edit_net(&own, &e);
    Flat flat = {.own = &own, .e = &e, .n = &n};
    SIZED(&own, flat.group, e.f.n);
    FILL(flat.group, NONE);
    // The largest first, so that its plane is known well.
    Longests large = {0}, long_ = {0};
    Ids todo = {0}, group_n = {0};
    const double off = edit_span(&e) * 3e-6;
    for (uint32_t f = 0; f < e.f.n; f++) PUSH(&own, large, (Longest){dlen(edit_area(&e, f)), f});
    qsort(large.p, large.n, sizeof *large.p, longer);
    for (size_t i = 0; i < large.n; i++) {
        const uint32_t seed = large.p[i].edge;
        if (AT(flat.group, seed) != NONE || AT(e.f, seed).n != 3) continue;
        const D3 at = edit_middle(&e, seed), way = edit_normal(&e, seed);
        const uint32_t g = (uint32_t)group_n.n;
        uint32_t many = 1;
        AT(flat.group, seed) = g;
        todo.n = 0;
        PUSH(&own, todo, seed);
        while (todo.n) {
            const uint32_t f = todo.p[--todo.n];
            for (uint32_t k = 0; k < 3; k++) {
                const uint32_t t = edit_twin(&n, AT(e.f, f).from + k), o = t == NONE ? NONE : AT(n.face, t);
                if (o == NONE || AT(flat.group, o) != NONE || AT(e.f, o).n != 3 || AT(e.f, o).inner != AT(e.f, f).inner || !level(&flat, o, at, way, off)) continue;
                AT(flat.group, o) = g;
                many++;
                PUSH(&own, todo, o);
            }
        }
        PUSH(&own, group_n, many);
    }
    // Over the longest edges first; what is left alone and bent is paired where two make four good sides.
    Ids up = {0};
    EditSets loops = {0};
    for (uint32_t f = 0; f < e.f.n; f++) {
        Ids l = {0};
        for (uint32_t k = 0; k < AT(e.f, f).n; k++) PUSH(&own, l, AT(e.c, AT(e.f, f).from + k));
        PUSH(&own, loops, l);
        PUSH(&own, up, f);
    }
    for (uint32_t i = 0; i < n.e.n; i++) {
        const EditEdge *x = &n.e.p[i];
        const uint32_t f = edit_face_at(&n, x, 0), g = edit_face_at(&n, x, 1);
        if (x->many != 2 || f == NONE || g == NONE || AT(flat.group, f) == NONE || AT(flat.group, f) != AT(flat.group, g)) continue;
        PUSH(&own, long_, (Longest){dlen(dsub(AT(e.at, x->a), AT(e.at, x->b))), i});
    }
    if (long_.n) qsort(long_.p, long_.n, sizeof *long_.p, longer);
    for (int round_ = 0; round_ < 3; round_++) {
        bool any = false;
        for (size_t i = 0; i < long_.n; i++) {
            const EditEdge *x = &AT(n.e, long_.p[i].edge);
            const uint32_t f = top_of(&up, edit_face_at(&n, x, 0)), g = top_of(&up, edit_face_at(&n, x, 1));
            Ids both = {0};
            if (f == g || !merged(&own, &AT(loops, f), &AT(loops, g), x->a, x->b, &both)) continue;
            AT(loops, f) = both;
            AT(up, g) = f;
            any = true;
        }
        if (!any) break;
    }
    Longests pairs = {0};
    for (uint32_t i = 0; i < n.e.n; i++) {
        const EditEdge *x = &n.e.p[i];
        const uint32_t f = edit_face_at(&n, x, 0), g = edit_face_at(&n, x, 1);
        if (x->many != 2 || f == NONE || g == NONE || AT(flat.group, f) == NONE || AT(flat.group, g) == NONE || AT(group_n, AT(flat.group, f)) != 1 || AT(group_n, AT(flat.group, g)) != 1) continue;
        if (AT(e.f, f).inner != AT(e.f, g).inner) continue;
        const uint32_t q[4] = {x->a, AT(e.c, edit_prev(&e, &n, x->c[1])), x->b, AT(e.c, edit_prev(&e, &n, x->c[0]))};
        const double good = q[1] == q[3] ? 0. : paired(&e, q, edit_normal(&e, f), edit_normal(&e, g));
        // Alike to a thousandth: in the order they lie, so that a grid's own pairs come out.
        if (good > 0.) PUSH(&own, pairs, (Longest){round(good * 1e3), i});
    }
    if (pairs.n) qsort(pairs.p, pairs.n, sizeof *pairs.p, longer);
    for (size_t i = 0; i < pairs.n; i++) {
        const EditEdge *x = &AT(n.e, pairs.p[i].edge);
        const uint32_t f = edit_face_at(&n, x, 0), g = edit_face_at(&n, x, 1);
        Ids both = {0};
        if (AT(up, f) != f || AT(up, g) != g || AT(loops, f).n != 3 || AT(loops, g).n != 3 || !merged(&own, &AT(loops, f), &AT(loops, g), x->a, x->b, &both)) continue;
        AT(loops, f) = both;
        AT(up, g) = f;
    }
    // A point that lies on a line of every face round it is a corner of none: nobody would have set it.
    Ids of = {0}, straight = {0};
    SIZED(&own, of, e.at.n); SIZED(&own, straight, e.at.n);
    FILL(of, 0); FILL(straight, 0);
    for (uint32_t f = 0; f < e.f.n; f++) {
        if (AT(up, f) != f) continue;
        const Ids *l = &AT(loops, f);
        for (size_t k = 0; k < l->n; k++) {
            const uint32_t v = l->p[k];
            const D3 a = dsub(AT(e.at, v), AT(e.at, l->p[(k + l->n - 1) % l->n])), b = dsub(AT(e.at, l->p[(k + 1) % l->n]), AT(e.at, v));
            AT(of, v)++;
            if (l->n > 3 && AT(flat.group, f) != NONE && ddot(a, b) > 0. && dlen(dcross(a, b)) < 1e-5 * dlen(a) * dlen(b)) AT(straight, v)++;
        }
    }
    for (uint32_t f = 0; f < e.f.n; f++) {
        if (AT(up, f) != f) { edit_reface(&w, f, NULL, 0); continue; }
        const Ids *l = &AT(loops, f);
        Ids now = {0};
        for (size_t k = 0; k < l->n; k++) if (AT(of, l->p[k]) > 2 || AT(straight, l->p[k]) != AT(of, l->p[k])) PUSH(&own, now, l->p[k]);
        if (now.n >= 3) edit_reface(&w, f, now.p, now.n);
    }
    edit_settle(&w);
    *out = e;
    mem_close(&own);
    return NULL;
}

// ---- the way out
static bool bulges(const EditMesh *e, const EditFace *x) {
    D3 way = {{0., 0., 0.}};
    for (uint32_t k = 0; k < x->n; k++) way = dadd(way, dcross(dsub(AT(e->at, AT(e->c, x->from + k)), AT(e->at, AT(e->c, x->from))), dsub(AT(e->at, AT(e->c, x->from + (k + 1) % x->n)), AT(e->at, AT(e->c, x->from)))));
    way = dway(way);
    for (uint32_t k = 0; k < x->n; k++) {
        const D3 p = AT(e->at, AT(e->c, x->from + k)), a = dsub(AT(e->at, AT(e->c, x->from + (k + 1) % x->n)), p), b = dsub(AT(e->at, AT(e->c, x->from + (k + x->n - 1) % x->n)), p);
        if (!(ddot(dcross(a, b), way) > 1e-4 * dlen(a) * dlen(b))) return false;
    }
    return true;
}
Mesh edit_closed(Mem *mem, const EditMesh *e) {
    Mem own;
    mem_open(&own);
    V3s at = {0};
    Ids from = {0}, c = {0}, label = {0};
    Floats wear = {0}, inner = {0};
    for (size_t i = 0; i < e->at.n; i++) PUSH(&own, at, small(e->at.p[i]));
    PUSH(&own, from, 0);
    for (size_t f = 0; f < e->f.n; f++) {
        const EditFace *x = &e->f.p[f];
        Ids cut = {0};
        const bool as_is = x->n == 3 || (x->n == 4 && bulges(e, x));
        if (as_is) for (uint32_t k = 0; k < x->n; k++) PUSH(&own, cut, AT(e->c, x->from + k));
        else edit_ears(&own, &e->at, &AT(e->c, x->from), x->n, &cut);
        for (size_t k = 0; k < cut.n; k++) {
            PUSH(&own, c, cut.p[k]);
            if (as_is ? k + 1 < cut.n : k % 3 != 2) continue;
            PUSH(&own, from, (uint32_t)c.n);
            PUSH(&own, wear, x->wear);
            PUSH(&own, inner, x->inner);
            PUSH(&own, label, x->label);
        }
    }
    // A mark is a number at each point: where faces that have it meet others that have not, each side gets a point of its own, or it would run over.
    Ids was = {0}, has = {0};
    if (e->shown.n) {
        Ids on = {0}, next = {0};
        SIZED(&own, on, e->at.n);
        for (size_t v = 0; v < e->at.n; v++) for (uint32_t k = 0; k < e->shown.n; k++) if (edit_has(e, AT(e->label, v), e->shown.p[k])) on.p[v] |= 1u << k;
        for (size_t i = 0; i < e->e.n; i++) for (uint32_t k = 0; k < e->shown.n; k++) if (edit_has(e, e->e.p[i].label, e->shown.p[k])) { AT(on, e->e.p[i].a) |= 1u << k; AT(on, e->e.p[i].b) |= 1u << k; }
        for (size_t v = 0; v < e->at.n; v++) { PUSH(&own, was, (uint32_t)v); PUSH(&own, has, NONE); PUSH(&own, next, NONE); }
        for (size_t f = 0; f + 1 < from.n; f++) {
            uint32_t mine = 0;
            for (uint32_t k = 0; k < e->shown.n; k++) if (edit_has(e, AT(label, f), e->shown.p[k])) mine |= 1u << k;
            for (uint32_t i = from.p[f]; i < from.p[f + 1]; i++) {
                uint32_t v = AT(c, i);
                const uint32_t want = mine | AT(on, v);
                while (AT(has, v) != NONE && AT(has, v) != want && AT(next, v) != NONE) v = AT(next, v);
                if (AT(has, v) != NONE && AT(has, v) != want) {
                    const uint32_t o = (uint32_t)at.n;
                    AT(next, v) = o;
                    PUSH(&own, at, AT(at, v));
                    PUSH(&own, was, AT(was, v));
                    PUSH(&own, has, NONE);
                    PUSH(&own, next, NONE);
                    v = o;
                }
                AT(has, v) = want;
                AT(c, i) = v;
            }
        }
    }
    Mesh m = mesh_of_faces(mem, at, from, c);
    // Each of its own memory, as a mesh's lists are.
    const Data a = {.kind = OF_F32, .f32 = wear}, b = {.kind = OF_F32, .f32 = inner};
    if (!mesh_set(mem, &m, "wear", BY_FACE, &a) || !mesh_set(mem, &m, "inner", BY_FACE, &b)) give_up("a mesh with fewer numbers than faces");
    solid_box_uv(mem, &m, 3, 1., d2(0., 0.));
    for (size_t l = 0; l < e->layers.n; l++) {
        Data d = {.kind = OF_F32, .f32 = e->layers.p[l].v};
        Floats v = {0};
        if (was.n) { for (size_t i = 0; i < was.n; i++) PUSH(&own, v, AT(e->layers.p[l].v, was.p[i])); d.f32 = v; }
        (void)mesh_set(mem, &m, e->layers.p[l].name, BY_POINT, &d);
    }
    for (uint32_t k = 0; k < e->shown.n; k++) {
        Floats v = {0};
        for (size_t i = 0; i < has.n; i++) PUSH(&own, v, has.p[i] != NONE && has.p[i] >> k & 1 ? 1.f : 0.f);
        const Data d = {.kind = OF_F32, .f32 = v};
        (void)mesh_set(mem, &m, edit_why(mem, "mark:%s", AT(e->names, e->shown.p[k])), BY_POINT, &d);
    }
    mem_close(&own);
    return m;
}
EditMesh edit_copy(Mem *mem, const EditMesh *e) {
    EditMesh o = {0};
    #define ALL(list) do { SIZED(mem, o.list, e->list.n); copy(o.list.p, e->list.p, e->list.n * sizeof *e->list.p); } while (0)
    ALL(at); ALL(label); ALL(f); ALL(c); ALL(e); ALL(names); ALL(sets); ALL(layers); ALL(shown);
    #undef ALL
    for (size_t i = 0; i < o.names.n; i++) o.names.p[i] = edit_why(mem, "%s", e->names.p[i]);
    for (size_t i = 0; i < o.sets.n; i++) { Ids l = {0}; SIZED(mem, l, e->sets.p[i].n); copy(l.p, e->sets.p[i].p, l.n * sizeof *l.p); o.sets.p[i] = l; }
    for (size_t i = 0; i < o.layers.n; i++) {
        EditLayer l = {.name = edit_why(mem, "%s", e->layers.p[i].name)};
        SIZED(mem, l.v, e->layers.p[i].v.n);
        copy(l.v.p, e->layers.p[i].v.p, l.v.n * sizeof *l.v.p);
        o.layers.p[i] = l;
    }
    return o;
}
