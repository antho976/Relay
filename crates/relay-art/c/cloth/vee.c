// The front of a coat cut away to a V, from beside the neck down to its first button: src/cloth/vee.rs in C. It is cut once the coat has
// fallen, so that it hangs as whole cloth does and keeps its neckline.
#include "cloth/in.h"

/// How much of half the neckline's width the V has at its top.
static const double WIDE = 0.8;
typedef struct { double lo, hi; size_t n; } Span;
static Span span(const ClothPattern *p, const char *name, int k) {
    Span s = {MOST, -MOST, 0};
    for (size_t i = 0; i < p->lines.n; i++) if (named(AT(p->lines, i).name, name)) {
        Ids l = AT(p->lines, i).v;
        s.n += l.n;
        for (size_t j = 0; j < l.n; j++) { double x = AT(p->at, AT(l, j)).c[k]; s.lo = least(s.lo, x); s.hi = most(s.hi, x); }
    }
    return s;
}
static D2 mix(D2 a, D2 b, double s) { return d2(a.c[0] + (b.c[0] - a.c[0]) * s, a.c[1] + (b.c[1] - a.c[1]) * s); }

/// Cut in place; what has no open front, or no neckline, stays as it is.
void cloth_vee(Mem *mem, ClothPattern *p) {
    Span front = span(p, "front", 2), wide_ = span(p, "neck", 0), deep_ = span(p, "neck", 1);
    if (front.n < 6 || wide_.n < 6) return;
    Mem own;
    mem_open(&own);
    Mem *m = &own;
    double middle = (wide_.lo + wide_.hi) / 2., half = (wide_.hi - wide_.lo) / 2., low = (double)lapel_ends((float)front.lo, (float)front.hi);
    // Before the shoulders: the back of a neckline is as near the middle.
    double deep = (deep_.lo + deep_.hi) / 2.;
    Reals past = {0};
    Flags fore = {0};
    size_t n = p->at.n;
    for (size_t v = 0; v < n; v++) {
        // How wide it is at a height: a hair hollow, as a lapel's roll is.
        D3 q = AT(p->at, v);
        double x = most((q.c[2] - low) / (front.hi - low), 0.);
        PUSH(m, past, fabs(q.c[0] - middle) - half * WIDE * pow(x, 1.12));
    }
    for (size_t t = 0; t < p->tris.n; t++) {
        bool is = true;
        double y = -0.;
        for (int k = 0; k < 3; k++) { D3 q = AT(p->at, AT(p->tris, t).v[k]); is &= q.c[2] > low - 0.02; y += q.c[1]; }
        PUSH(m, fore, is && y / 3. < deep);
    }
    // ---- points near the line go onto it, but for those on an edge or a seam: they keep their places. `one`: 1 at one place of the flat
    // cloth, 2 at more
    Flags one = {0}, edge = {0}, goes = {0};
    D2s flat = {0};
    Ids to = {0};
    Reals by = {0};
    ZEROED(m, one, n);
    ZEROED(m, edge, n);
    ZEROED(m, goes, n);
    ZEROED(m, flat, n);
    ZEROED(m, to, n);
    ZEROED(m, by, n);
    for (size_t t = 0; t < p->tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t v = AT(p->tris, t).v[k];
        D2 f = AT(p->flat, t).p[k], *o = &AT(flat, v);
        if (!AT(one, v)) { AT(one, v) = 1; *o = f; } else if (AT(one, v) == 1 && !(o->c[0] == f.c[0] && o->c[1] == f.c[1])) AT(one, v) = 2;
    }
    for (size_t i = 0; i < p->lines.n; i++) for (size_t j = 0; j < AT(p->lines, i).v.n; j++) AT(edge, AT(AT(p->lines, i).v, j)) = 1;
    for (size_t t = 0; t < p->tris.n; t++) if (AT(fore, t)) for (int k = 0; k < 3; k++) {
        uint32_t v = AT(p->tris, t).v[k], w = AT(p->tris, t).v[(k + 1) % 3];
        double a = AT(past, v), b = AT(past, w);
        if (a * b >= 0.) continue;
        double s = a / (a - b);
        for (int i = 0; i < 2; i++) {
            uint32_t x = i ? w : v, y = i ? v : w;
            double l = i ? 1. - s : s;
            if (l < 0.36 && !AT(edge, x) && AT(one, x) == 1 && AT(one, y) == 1 && (!AT(goes, x) || l < AT(by, x) || (l == AT(by, x) && y < AT(to, x)))) { AT(goes, x) = 1; AT(by, x) = l; AT(to, x) = y; }
        }
    }
    D3s was = COPY_OF(m, p->at);
    for (size_t v = 0; v < n; v++) if (AT(goes, v)) { AT(p->at, v) = dadd(dmul(AT(was, v), 1. - AT(by, v)), dmul(AT(was, AT(to, v)), AT(by, v))); AT(past, v) = 0.; }
    for (size_t t = 0; t < p->tris.n; t++) for (int k = 0; k < 3; k++) { uint32_t v = AT(p->tris, t).v[k]; if (AT(goes, v)) AT(p->flat, t).p[k] = mix(AT(flat, v), AT(flat, AT(to, v)), AT(by, v)); }
    p->at = COPY_OF(mem, p->at);
    // ---- the rest cut in two along it, and what is inside of it gone
    Book mid = book_of(m, 256);
    Tris tris = p->tris;
    Flat3s old = p->flat;
    Side3s sides = p->sides;
    Flags cut = {0};
    ZEROED(m, cut, n);
    p->tris = (Tris){0};
    p->flat = (Flat3s){0};
    p->sides = (Side3s){0};
    for (size_t i = 0; i < tris.n; i++) {
        Tri t = AT(tris, i);
        double s[3];
        bool out = true, in = true;
        for (int k = 0; k < 3; k++) { s[k] = AT(past, t.v[k]); out &= s[k] >= 0.; in &= s[k] <= 0.; }
        if (!AT(fore, i) || out) { PUSH(mem, p->tris, t); PUSH(mem, p->flat, AT(old, i)); if (p->sided) PUSH(mem, p->sides, AT(sides, i)); continue; }
        for (int k = 0; k < 3; k++) if (s[k] == 0.) AT(cut, t.v[k]) = 1;
        if (in) continue;
        // Round it, with where the line crosses its sides.
        uint32_t ring[6];
        D2 on[6];
        int many = 0;
        for (int k = 0; k < 3; k++) {
            int j = (k + 1) % 3;
            if (s[k] >= 0.) { ring[many] = t.v[k]; on[many] = AT(old, i).p[k]; many++; }
            if (s[k] * s[j] < 0.) {
                double x = s[k] / (s[k] - s[j]);
                uint32_t *v = book_at(&mid, side_key(t.v[k], t.v[j]));
                if (*v == NOT_ONE) {
                    *v = (uint32_t)p->at.n;
                    D3 q = dadd(dmul(AT(p->at, t.v[k]), 1. - x), dmul(AT(p->at, t.v[j]), x));
                    PUSH(mem, p->at, q);
                    PUSH(m, past, 0.);
                    PUSH(m, cut, 1);
                }
                ring[many] = *v;
                on[many] = mix(AT(old, i).p[k], AT(old, i).p[j], x);
                many++;
            }
        }
        // How much longer it is cut than it is on the flat stays.
        double much = 0.;
        if (p->sided) {
            double l = -0., k = -0.;
            for (int a = 0; a < 3; a++) { l += hypot2(AT(old, i).p[a], AT(old, i).p[(a + 1) % 3]); k += AT(sides, i).l[a]; }
            much = k / most(l, 1e-9);
        }
        for (int a = 1; a + 1 < many; a++) {
            Flat3 f = {{on[0], on[a], on[a + 1]}};
            PUSH(mem, p->tris, (Tri){{ring[0], ring[a], ring[a + 1]}});
            PUSH(mem, p->flat, f);
            if (p->sided) { Side3 l; for (int k = 0; k < 3; k++) l.l[k] = most(hypot2(f.p[k], f.p[(k + 1) % 3]) * much, 1e-5); PUSH(mem, p->sides, l); }
        }
    }
    // ---- only the points still in it, and its edges anew: the V is the front's
    RimNames rim = {0}, rims = {0};
    ZEROED(m, rim, p->at.n);
    // The ends of the others are the front's own.
    for (int turn = 0; turn < 2; turn++) for (size_t i = 0; i < p->lines.n; i++) {
        ClothLine l = AT(p->lines, i);
        if (named(l.name, "front") == (turn == 1)) for (size_t j = 0; j < l.v.n; j++) AT(rim, AT(l.v, j)) = l.name;
    }
    for (size_t v = 0; v < cut.n; v++) if (AT(cut, v)) AT(rim, v) = "front";
    Ids name = {0};
    D3s at = {0};
    SIZED(m, name, p->at.n);
    FILL(name, NOT_ONE);
    for (size_t t = 0; t < p->tris.n; t++) for (int k = 0; k < 3; k++) {
        uint32_t *v = &AT(p->tris, t).v[k];
        if (AT(name, *v) == NOT_ONE) { AT(name, *v) = (uint32_t)at.n; PUSH(mem, at, AT(p->at, *v)); PUSH(m, rims, AT(rim, *v)); }
        *v = AT(name, *v);
    }
    p->at = at;
    for (int i = 0; i < 2; i++) {
        Ids *l = i ? &p->arms : &p->held, kept = {0};
        for (size_t j = 0; j < l->n; j++) if (AT(name, AT(*l, j)) != NOT_ONE) PUSH(mem, kept, AT(name, AT(*l, j)));
        *l = kept;
    }
    p->lines = cloth_borders(mem, p->tris, rims);
    mem_close(&own);
}
